/* This file is part of 3hs
 * Copyright (C) 2021-2026 hShop developer team
 *
 * This program is free software: you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free Software
 * Foundation, either version 3 of the License, or (at your option) any later
 * version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program. If not, see <https://www.gnu.org/licenses/>.
 */

#include "circular_queue.hh"
#include "httpclient.hh"
#include "settings.hh"
#include "install.hh"
#include "thread.hh"
#include "error.hh"
#include "panic.hh"
#include "log.hh"
#include "mng.hh"

#include <3ds.h>
#include <filesystem>

namespace ui
{
	void scan_keys();
	u32 kDown();
	u32 kHeld();
}

using expandable_binary_data_type = std::basic_string<u8>;
namespace fs = std::filesystem;

namespace install {
	Handle active_dl_handle = DL_HANDLE_INVALID;
	InstallType active_dl_type = InstallType::None;
}
using install::active_dl_handle;
using install::active_dl_type;
using install::InstallType;

/* defined in file_fwd.cc */
Result install_forwarder(u8 *data, size_t len);

enum class ThreadState {
	Installing,
	Timeout,
	Abort,
	Finished,
};

struct thread_data {
	http::ResumableDownload *downloader;
	get_url_func *get_url;
	ctr::Event thread_to_ui_event;
	ctr::Event ui_to_thread_event;
	Result last_result;
	ThreadState state;
	u32 known_offset;
	u32 known_size;

	thread_data() :
		thread_to_ui_event(ctr::Event::ResetType::Oneshot),
		ui_to_thread_event(ctr::Event::ResetType::Oneshot),
		known_offset(0), known_size(0)
	{}
};

static void install_generic_thread_main(thread_data *data)
{
	std::string url;
	Result res;

	data->downloader->set_notify_event(&data->thread_to_ui_event);

	if(!ISET_RESUME_DOWNLOADS)
	{
		res = (*data->get_url)(url);
		if(R_FAILED(res))
		{
			elog("failed to fetch URL: %08lX", res);
			goto out;
		}
		data->downloader->set_target(url, HTTPC_METHOD_GET);
		res = data->downloader->execute_once();
	}
	else
	{
		while(data->state == ThreadState::Installing)
		{
			res = (*data->get_url)(url);
			if(R_SUCCEEDED(res))
			{
				data->downloader->set_target(url, HTTPC_METHOD_GET);
				res = data->downloader->execute_once();
				if(R_FAILED(res))
					elog("Failed to execute_once: %08lX", res);
			}
			else elog("Failed to fetch URL: %08lX", res);

			if(R_MODULE(res) == RM_HTTP)
			{
				/* there has probably been a timeout, we have to
				 * show this to the user and continue in due time */
				data->last_result = res;
				data->state = ThreadState::Timeout;
				data->thread_to_ui_event.signal();
				data->ui_to_thread_event.wait();
				/* the ui thread will set data->state to ThreadState::Insalling
				 * or ThreadState::Abort depending on what the user wants */
				continue;
			}

			/* Two cases:
			 *  - install succeeded: result is 0 and the above if is not reached; we want to break
			 *  - install failed (non-http error): result is not 0 and the above is not reached; we want to break */
			break;
		}
		if(data->state == ThreadState::Abort)
			res = APPERR_CANCELLED;
	}

out:
	data->last_result = res;
	data->state = ThreadState::Finished;
	data->thread_to_ui_event.signal();
	return;
}

static Result install_generic(http::ResumableDownload *downloader, thread_data &data, get_url_func *get_url, prog_func *on_progress, bool size_unknown)
{
	data.state = ThreadState::Installing;
	data.downloader = downloader;
	data.get_url = get_url;
	data.last_result = 0;

	// launch the actual install thread
	ctr::thread<thread_data *> install_generic_thread(install_generic_thread_main, 1, (thread_data *)&data);

	while (1)
	{
		data.thread_to_ui_event.wait();
		if (data.state == ThreadState::Finished) {
			/* the installation process is finished; we can exit this loop */
			break;
		} else if (data.state == ThreadState::Timeout) {
			/* the install thread wants us to display a timeout to the user */
			if (ui::timeoutscreen(data.last_result, 10)) data.state = ThreadState::Abort;
			else                                        data.state = ThreadState::Installing;
			if (on_progress) (*on_progress)(downloader->downloaded(), downloader->maybe_total_size());
			data.ui_to_thread_event.signal();
		} else if (on_progress && data.state == ThreadState::Installing) {
			/* the install thread wants us to simply update the progress */
			if (!size_unknown) /* if we know the file size in advance, we can track progress per chunk */
				(*on_progress)(data.known_offset, data.known_size);
			else /* if we don't, all we can go off of is the downloader */
				(*on_progress)(downloader->downloaded(), downloader->maybe_total_size());
		}
		/* now we check if the user wants to abort */
		/* TODO: Ideally we'd subscribe to an event that tells us when
		 *       a button is pressed... */
		ui::scan_keys();
		/* The abort() will cause the ResumableDownload to return APPERR_CANCELLED, which in
		 * turn is futher thrown down more to cause an abort when ready to cancel */
		if(!aptMainLoop() || ((ui::kDown() | ui::kHeld()) & (KEY_B | KEY_START)))
			downloader->abort();
	}

	install_generic_thread.join();
	return data.last_result;
}

static bool have_enough_space(ctr::InstallDestination dest, u32 min_space)
{
	u64 freeSpace;
	Result res;
	if(R_FAILED(res = ctr::mng::get_free_space(dest, &freeSpace)))
		return false;
	return min_space <= freeSpace;
}

void install::global_abort()
{
	if (active_dl_handle != DL_HANDLE_INVALID)
	{
		switch (active_dl_type) {
		case InstallType::CIA:
			AM_CancelCIAInstall(active_dl_handle);
		default: /* not supposed to happen anyway */
			svcCloseHandle(active_dl_handle);
			break;
		case InstallType::File:
			FSFILE_Close(active_dl_handle); /* includes svcCloseHandle */
			break;
		}
		active_dl_handle = DL_HANDLE_INVALID;
		active_dl_type = InstallType::None;
	}
}

struct TitleInformation {
	ctr::title_id tid;
	u64 file_size;
	bool isKTR;
	u16 version;
};

struct Chunk {
	void *ptr;
	u32 size;
	u32 offset;
};

static Result install_generic_file(get_url_func *get_url, prog_func *on_progress, bool reinstallable, const std::string& destdir, bool dev_auth = true)
{
	panic_assert(active_dl_handle == DL_HANDLE_INVALID, "[file] May only have one download at a time");
	/* check if the parent directory exists */
	fs::path dirpath(destdir);
	std::error_code ec{};

	if (!fs::create_directories(dirpath, ec) && (!fs::exists(dirpath, ec) || !fs::is_directory(dirpath, ec)))
		return APPERR_PARENT_DIR_CREATE_FAIL;

	/* all good */

	http::ResumableDownload downloader(true, true, dev_auth);
	downloader.use_filename();

	thread_data data {};
	Handle fileHandle = 0;
	Result res = 0;
	u32 written = 0;
	FS_Archive sdmc = 0;
	std::u16string fullpath = { 0 };
	FS_Path fs_path {};
	bool file_written = false;

	if (R_FAILED(res = FSUSER_OpenArchive(&sdmc, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""))))
		return res;

	downloader.on_total_size_try_get([&]() -> Result {
		if (!downloader.maybe_total_size())
			return APPERR_NOSIZE;

		if (downloader.filename().empty())
			return APPERR_FILENAME_GET_FAIL;

		fullpath = std::move((dirpath / downloader.filename()).u16string());
		fs_path = fsMakePath(PATH_UTF16, fullpath.c_str());

		Handle tmp = 0;
		Result exist_res = FSUSER_OpenFile(&tmp, sdmc, fs_path, FS_OPEN_READ, 0);
		FSFILE_Close(tmp);

		if (R_SUCCEEDED(exist_res)) {
			if (reinstallable || ISET_DEFAULT_REINSTALL) {
				if (R_FAILED(FSUSER_DeleteFile(sdmc, fs_path))) {
					return APPERR_FILE_DELETE_FAIL;
				}
			} else {
				return APPERR_NOREINSTALL;
			}
		}

		if (!have_enough_space(ctr::InstallDestination::SDMC, downloader.maybe_total_size()))
			return APPERR_NOSPACE;

		res = FSUSER_OpenFile(&fileHandle, sdmc, fs_path, FS_OPEN_CREATE | FS_OPEN_WRITE, 0);
		active_dl_handle = fileHandle;
		active_dl_type = InstallType::File;
		if(R_FAILED(res)) return res;
		return FSFILE_SetSize(fileHandle, downloader.maybe_total_size());
	});

	downloader.on_chunk([&](size_t chunk_size) -> Result {
		u32 written = 0;
		file_written = true;
		res = FSFILE_Write(fileHandle, &written, downloader.downloaded(), downloader.data_buffer(), chunk_size, FS_WRITE_FLUSH);
		if (R_FAILED(res)) return res;
		if (written != chunk_size)
			return APPERR_INCOMPLETE_WRITE;
		return res;
	});

	bool prev_home_allowed = aptIsHomeAllowed();
	aptSetHomeAllowed(false);

	res = install_generic(&downloader, data, get_url, on_progress, true);

	ilog("install_generic returned %08lX", res);

	if (fileHandle != DL_HANDLE_INVALID) {
		FSFILE_Close(fileHandle);
	}

	active_dl_type = InstallType::None;
	active_dl_handle = DL_HANDLE_INVALID;

	aptSetHomeAllowed(prev_home_allowed);

	ilog("final return of install_generic_file returned %08lX", res);
	if (R_FAILED(res) && file_written && !fullpath.empty() && fs::exists(fullpath, ec)) {
		FSUSER_DeleteFile(sdmc, fs_path); /* don't care about the result */
	}
	FSUSER_CloseArchive(sdmc);
	return res;
}

static Result install_generic_cia(get_url_func *get_url, prog_func *on_progress, bool reinstallable, const TitleInformation& info, bool hsapi_enabled, bool do_ver_check, bool dev_auth)
{
	panic_assert(active_dl_handle == DL_HANDLE_INVALID, "[cia] May only have one download at a time");

	/* firstly we perform the prerequisite checks */
	FS_MediaType dest = info.tid.installation_media();
	Result res;

	/* check if the title is already installed and perhaps reinstall */
	bool has_ticket = ctr::mng::ticket_exists(info.tid);
	bool has_title  = ctr::mng::title_exists(info.tid); /* we do not need to check on gamecart here because we can't reinstall on gamecart (duh) */
	if(has_ticket && !has_title)
	{
		ctr::mng::delete_ticket(info.tid.raw);
		/* reload dbs */
		AM_QueryAvailableExternalTitleDatabase(NULL);
	}
	AM_TitleEntry entry;
	/* only reinstall if we want to update */
	/* TODO: We should probably attempt to get this info from the CIA when the first chunk downloads */
	if(has_title && !(R_FAILED(ctr::mng::get_title_entry(info.tid.raw, entry)) || entry.version > info.version))
	{
		if(reinstallable || ISET_DEFAULT_REINSTALL)
		{
			FS_MediaType mydest;
			ctr::title_id mytid;
			if(R_FAILED(res = APT_GetAppletInfo((NS_APPID) envGetAptAppId(), &mytid.raw, (u8 *) &mydest, nullptr, nullptr, nullptr)))
				return res;
			/* we can only delete titles that are not ourselves */
			if(envIsHomebrew() || mytid != info.tid || mydest != dest)
			{
				if(R_FAILED(res = ctr::mng::delete_title(info.tid.raw, ctr::mng::DeleteTitleFlag::DeleteTicket | ctr::mng::DeleteTitleFlag::CheckExist)))
					return res;
				/* reload dbs */
				AM_QueryAvailableExternalTitleDatabase(NULL);
			}
		}
		else return APPERR_NOREINSTALL;
	}

	/* check if the title is meant exclusively for the "new" series */
	if(info.isKTR && !ctr::mng::is_n3ds())
		return APPERR_NOSUPPORT;

	/* we can only start the CIA installation a bit later due to
	 * some checks requiring file size, which is gotten through
	 * downloader.on_total_size_try_get() */

	http::ResumableDownload downloader(hsapi_enabled, do_ver_check, dev_auth);
	Handle ciaHandle = DL_HANDLE_INVALID;
	u32 written;

	thread_data data {};
	CircularQueue<Chunk> chunks;
	LightEvent stop_am_thread;
	LightEvent_Init(&stop_am_thread, RESET_STICKY);
	Result am_res = 0;

	ctr::thread<> am_thread([&]() -> void {
		u32 written;

		while(!LightEvent_TryWait(&stop_am_thread))
		{
			const Chunk chunk = chunks.dequeue();

			if (!chunk.ptr) break;

			/* we don't need to add the FS_WRITE_FLUSH flag because AM just ignores write flags... */
			am_res = FSFILE_Write(ciaHandle, &written, chunk.offset, chunk.ptr, chunk.size, 0);
			free(chunk.ptr);

			/* if we failed to write the cia abort the downloader */
			if(R_FAILED(am_res))
			{
				downloader.abort();
				break;
			}

			if (info.file_size != -1ULL) {
				data.known_offset = chunk.offset + chunk.size;
				data.known_size = info.file_size;
			}
		}
	}, 1);

	downloader.on_total_size_try_get([&]() -> Result {
		if(!downloader.maybe_total_size())
			return APPERR_NOSIZE;
		/* we do a little "do we have the required size" check before we do the actual work */
		ctr::InstallDestination dest = info.tid.detect_dest();
		if(!have_enough_space(dest, downloader.maybe_total_size()))
			return APPERR_NOSPACE;

		/* just here can we actually start installing */
		res = AM_StartCiaInstall(dest.to_mediatype(), &ciaHandle);
		if(R_FAILED(res)) ciaHandle = DL_HANDLE_INVALID;
		active_dl_handle = ciaHandle;
		active_dl_type = InstallType::CIA;
		return res;
	});

	downloader.on_chunk([&](size_t chunk_size) -> Result {
		/* first we copy the data into a chunk and push it into the queue */
		void *buf_copy = malloc(chunk_size);

		if (!buf_copy)
			return APPERR_OUT_OF_MEM;

		memcpy(buf_copy, downloader.data_buffer(), chunk_size);
		do {
			if (chunks.try_enqueue(Chunk { .ptr = buf_copy, .size = chunk_size, .offset = downloader.downloaded() })) {
				return 0;
			}

			svcSleepThread(0); /* yield just in case */
		} while (!downloader.is_exiting());

		free(buf_copy);
		return 0;
	});

	/*
		home menu polls AM, and if this is done while something is installing, it will crash.
		thus, we must disallow suspending while a title is installing
	*/
	bool homeAllowedRestore = aptIsHomeAllowed();
	aptSetHomeAllowed(false);

	res = install_generic(&downloader, data, get_url, on_progress, info.file_size == -1ULL);

	do {
		if (chunks.try_enqueue(Chunk{})) {
			break;
		}
	} while (!am_thread.join(0));

	if (R_FAILED(res) || R_FAILED(am_res)) {
		LightEvent_Signal(&stop_am_thread);
	}

	/* wait for thread exit */
	am_thread.join();

	/* clean up any leftover chunks */
	while (!chunks.empty())
		free(chunks.dequeue().ptr);

	ilog("install_generic returned %08lX", res);
	ilog("AM thread returned %08lX", am_res);
	if(R_FAILED(am_res))
		res = am_res;

	/* finalize install */
	if (ciaHandle != DL_HANDLE_INVALID)
	{
		if(R_FAILED(res)) AM_CancelCIAInstall(ciaHandle);
		else              res = AM_FinishCiaInstall(ciaHandle);
		svcCloseHandle(ciaHandle);
	}
	active_dl_handle = DL_HANDLE_INVALID;
	active_dl_type = InstallType::None;

	aptSetHomeAllowed(homeAllowedRestore);

	ilog("final return of install_generic_cia is %08lX", res);
	return res;
}

static Result install_forwarder(get_url_func *get_url, prog_func *prog) {
	Result res = 0;
	ilog("installing installer content");

	expandable_binary_data_type content;
	http::ResumableDownload downloader(true, true, true);
	thread_data data {};

	downloader.on_total_size_try_get([&]() -> Result {
		if(!downloader.maybe_total_size())
			return APPERR_NOSIZE;
		/* file forwarders will always install to the SD card */
		if(!have_enough_space(ctr::InstallDestination::SDMC, downloader.maybe_total_size()))
			return APPERR_NOSPACE;
		content.reserve(downloader.maybe_total_size());
		return 0;
	});

	downloader.on_chunk([&](size_t chunk_size) -> Result {
		content.append(downloader.data_buffer(), chunk_size);
		return 0;
	});

	res = install_generic(&downloader, data, get_url, prog, true);
	if(R_FAILED(res)) return res;
	return install_forwarder((u8 *) content.c_str(), content.size());
}

Result install::net_cia(get_url_func get_url, ctr::title_id tid, prog_func prog, bool reinstallable, bool hsapi_enabled, bool do_ver_check, bool dev_auth)
{
	/* net_cia: both hsapi and do_ver_check should be configurable, we may not be downloading from hs */
	return install_generic_cia(&get_url, &prog, reinstallable, { tid, -1ULL, false, 0 }, hsapi_enabled, do_ver_check, dev_auth);
}

Result install::hs_title(const hsapi::Title& meta, prog_func prog, bool reinstallable)
{
	get_url_func get_url = [meta](std::string& ret) -> Result {
		return hsapi::get_download_link(ret, meta);
	};

	if (meta.platformType == hsapi::ContentPlatform::NTR)
		return install_generic_file(&get_url, &prog, reinstallable, settings::get()->nds_path);

	if(meta.flags & hsapi::TitleFlag::installer)
		return install_forwarder(&get_url, &prog);

	return install_generic_cia(&get_url, &prog, reinstallable,
			{ meta.tid, meta.size,
			  (meta.flags & hsapi::TitleFlag::is_ktr) || strncmp(meta.prod.c_str(), "KTR-", 4) == 0,
			  meta.version }, true, true, true); /* hs_cia: hsapi, do ver check, use dev auth */
}

