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

#include "httpclient.hh"
#include "dmn.hh"
#include "hsapi.hh"
#include "nblib/nblib/nb/single_object.hh"
#include "nblib/nblib/objects/result.hh"
#include "update.hh" /* includes net constants like USER_AGENT */
#include "o3ds_pipe.hh"
#include "o3ds_range.hh"
#include "o3ds_session.hh"
#if HTTP_BACKEND != HTTP_BACKEND_HTTPC
#error The O3DS installer requires the system httpc backend.
#endif
#include "error.hh"
#include "panic.hh"
#include "log.hh"
#include <string.h>
#include <unistd.h>
#include <mbedtls/base64.h>

#include "build/hscert_der.h"

#ifdef RELEASE
	#include <ui/base.hh>
#endif

#define MIN(a,b) ((a)<(b)?(a):(b))

#define TRYJ( expr ) if(R_FAILED(res = ( expr ))) goto fail
#define HTTP_MAX_REDIRECT 10

static http::ResumableDownload *current_download = nullptr;
static LightLock current_download_lock;
static u32 hscert_chain = 0;

static bool battery_is_critical()
{
	u8 level, state;
	PTMU_GetBatteryChargeState(&state);
	/* if we're charging we're not in critical condition */
	if(state) return false;
	PTMU_GetBatteryLevel(&level);
	/* i.e. critical for 5~0% */
	return level <= 1;
}

void http::ResumableDownload::global_abort()
{
	for(http::ResumableDownload *dl = current_download; dl; dl = dl->next)
		dl->abort_and_close();
	ResumableDownload::backend_global_deinit();
}

http::ResumableDownload::ResumableDownload(bool hsapi_enabled, bool version_check_enabled, bool dev_auth, o3ds::Pipe *stream)
	: stream(stream)
{
	this->hsapiEnabled = hsapi_enabled;
	this->versionCheckEnabled = version_check_enabled;
	if (dev_auth) this->requires_device_authentication();

	static_assert(ChunkMaxSize == o3ds::Pipe::block);
	this->buffer = stream ? stream->current() : malloc(ChunkMaxSize);
	panic_assert(this->buffer, "failed to allocate for download buffer");

	static bool lock_is_init = false;
	if(!lock_is_init)
	{
		LightLock_Init(&current_download_lock);
		lock_is_init = true;
	}
	ctr::LockedInScope slock { &current_download_lock };

	if(current_download)
	{
		this->next = current_download->next;
		if (this->next) this->next->prev = this;
		this->prev = current_download;
		current_download->next = this;
	}
	else
	{
		this->next = this->prev = nullptr;
		current_download = this;
	}
}

http::ResumableDownload::~ResumableDownload()
{
	ctr::LockedInScope slock { &current_download_lock };

	if(this->next) this->next->prev = this->prev;
	if(this->prev) this->prev->next = this->next;
	if(current_download == this)
	{
		panic_assert(!this->prev, "invalid state");
		current_download = this->next;
	}

	this->abort_and_close();
	if (!stream) free(this->buffer);
}

void http::ResumableDownload::rotate_buffer()
{
	if (stream) this->buffer = stream->current();
}

void http::ResumableDownload::abort_and_close()
{
	if(!this->in_progress())
		return;
	this->abort();
	while(this->in_progress())
		usleep(100000); /* the request thread owns the context and closes it */
}

void http::ResumableDownload::notify()
{
	if(this->notify_event)
		this->notify_event->signal();
}

Result http::ResumableDownload::execute_once()
{
	/* at this point we cannot execute anymore */
	if(this->flags & http::ResumableDownload::flag_exit)
		return APPERR_CANCELLED;

	/* we require the sleep lock for downloads and such, lets just ensure it's available */
	Result res = ctr::dmn::increase_sleep_lock_ref();
	if(R_FAILED(res)) elog("failed to acquire sleep lock: %08lX", res);
	res = this->perform_execute_once(this->url.c_str(), 0);
	ctr::dmn::decrease_sleep_lock_ref();
	return res;
}

#if HTTP_BACKEND == HTTP_BACKEND_HTTPC
void http::ResumableDownload::close_handle()
{
	if(!(this->flags & http::ResumableDownload::flag_exit))
		httpcCancelConnection(&this->hctx);
	httpcCloseContext(&this->hctx);
}

Result http::ResumableDownload::perform_execute_once(const char *url, int redirection_depth)
{
	u32 pos = 0, prev_pos = 0;
	size_t chunk_size = 0;
	Result res = 0, nres = 0;
	s32 status = 0;
	u32 chunk_num = 0;

	if(battery_is_critical())
		return APPERR_CRITICAL_BAT;

	if(R_FAILED(res = this->setup_handle(url)))
		return res;

	TRYJ(httpcBeginRequest(&this->hctx));
	TRYJ(httpcGetResponseStatusCodeTimeout(&this->hctx, (u32 *)&status, this->timeout));

	#if defined(EMULATOR) || defined(PRERELEASE)
	if (status < 0) {
		res = 0xD8A0A049;
		goto fail;
	}
	#endif


	/* we may need to redirect (status code 3xx) */
	if(status / 100 == 3)
	{
		if(redirection_depth == HTTP_MAX_REDIRECT)
		{
			elog("Reached maximum amount of redirects (%d)", HTTP_MAX_REDIRECT);
			res = APPERR_MAX_REDIRECTS;
			goto fail;
		}

		char newurl[1024];
		TRYJ(httpcGetResponseHeader(&this->hctx, "location", newurl, sizeof(newurl)));
		newurl[sizeof(newurl) - 1] = '\0';

		if (flags & flag_auth) {
			auto origin = [](std::string_view u) {
				return u.substr(0, u.find_first_of("/?#", 8));
			};
			if (origin(url) != origin(newurl)) {
				res = APPERR_NOSUPPORT;
				goto fail;
			}
		}
		this->flags &= ~flag_active;
		this->close_handle();
		if (is_exiting()) return APPERR_CANCELLED;
		return this->perform_execute_once(newurl, redirection_depth + 1);
	}

	if((this->downloadedSize == 0 && status != 200) || (this->downloadedSize != 0 && status != 206))
	{
		elog("Status code indicating failure, expected %d, got %ld", this->downloadedSize == 0 ? 200 : 206, status);
		if (this->downloadedSize == 0 && status == 413) {
			res = APPERR_TOO_LARGE;
			goto fail;
		}
		if (stream) {
			res = downloaded() ? APPERR_NORANGE : APPERR_NON200;
			goto fail;
		}
	}

	if (stream && downloaded()) {
		char range[96]{};
		if (R_FAILED(httpcGetResponseHeader(&hctx, "Content-Range", range, sizeof(range)-1)) ||
		    !o3ds::resume_matches(range, downloaded(), maybe_total_size())) {
			res = APPERR_NORANGE;
			goto fail;
		}
	}

#ifdef RELEASE
	// We _may_ require a different 3hs version
	if (this->versionCheckEnabled) { /* the idea is to made the version check optional because else updateserver:/3hs/version will fail... */
		char buffer[33] = { 0 };
		update::app_version server_version;
		bool bad_version = false; /* true if we either don't have a version or we have one and it's invalid */

		/* we can assume it doesn't have the header (which is considered as bad) if this fails */
		if((bad_version = R_FAILED(httpcGetResponseHeader(&this->hctx, "x-minimum", buffer, sizeof(buffer) - 1))) ||
			(bad_version = !server_version.parse(buffer, sizeof(buffer))) ||
			server_version > update::CUR_APP_VERSION) {

			// Return through normal cleanup so the writer joins and AM can cancel.
			elog("Missing/invalid X-Minimum or update required");
			res = bad_version ? APPERR_INVALID_VERSION_STRING : APPERR_NOSUPPORT;
			goto fail;
		}

		dlog("received app version %d.%d.%d from api", server_version.maj, server_version.min, server_version.patch);
	}
#endif

	if (this->flags & http::ResumableDownload::flag_file_name) {
		char filename[512+1] = { 0 };
		char filename_dec[256+1] = { 0 };
		size_t declen = 0;
		if(R_FAILED(res = httpcGetResponseHeader(&this->hctx, "x-filename", filename, sizeof(filename) - 1)) ||
			mbedtls_base64_decode((u8 *)filename_dec, sizeof(filename_dec) - 1, &declen, (u8 *)filename, strnlen(filename, sizeof(filename) - 1)) != 0) {
			res = APPERR_FILENAME_GET_FAIL;
			goto fail;
		}

		filename_dec[declen] = 0;

		this->file_name = std::string(filename_dec, declen);
	}

	if(!(this->flags & http::ResumableDownload::flag_size))
	{
		u32 length = 0;
		TRYJ(httpcGetDownloadSizeState(&this->hctx, nullptr, &length));
		this->totalSize = length;
		if(R_FAILED(res = this->on_total_size_try_get_()))
			goto fail;
		this->notify();
		this->flags |= http::ResumableDownload::flag_size;
	}

	panic_assert(this->buffer, "buffer should be allocated");


	do {
		if(battery_is_critical())
		{
			res = APPERR_CRITICAL_BAT;
			goto fail;
		}
		if(this->flags & http::ResumableDownload::flag_exit) goto cancel;
		res = httpcReceiveDataTimeout(&this->hctx, (u8 *) this->buffer, http::ResumableDownload::ChunkMaxSize, this->timeout);
		if(this->flags & http::ResumableDownload::flag_exit) goto cancel;


		nres = httpcGetDownloadSizeState(&this->hctx, &pos, nullptr);
		if(R_FAILED(nres)) res = nres;
		if((R_FAILED(res) && res != (Result) HTTPC_RESULTCODE_DOWNLOADPENDING))
		{
			elog("aborted http connection due to error: %08lX.", res);
			goto fail;
		}
		chunk_size = pos - prev_pos;
		if (pos < prev_pos || chunk_size > ChunkMaxSize ||
		    (!chunk_size && res == (Result)HTTPC_RESULTCODE_DOWNLOADPENDING) ||
		    (stream && (downloaded() > maybe_total_size() ||
		                chunk_size > maybe_total_size() - downloaded()))) {
			res = APPERR_INCOMPLETE_WRITE;
			goto fail;
		}
		if (this->hsapiEnabled && chunk_num == 0 && status != 200 && status != 206) {
			nb::Result nbres;
			if (nb::single_object::parse<nb::Result>(nbres, (u8 *)this->buffer, pos) == nb::StatusCode::SUCCESS) {
				res = hsapi::handle_nb_result(nbres);
				goto fail;
			}
		}
		if (chunk_size && R_FAILED(nres = this->on_chunk_(chunk_size))) {
			res = nres;
			goto fail;
		}
		this->downloadedSize += chunk_size;
		++chunk_num;
		this->notify();
		prev_pos = pos;
	} while(res == (Result) HTTPC_RESULTCODE_DOWNLOADPENDING);

	if(res == 0) this->notify();

fail:
	this->close_handle();
	this->flags &= ~(http::ResumableDownload::flag_active | http::ResumableDownload::flag_exit);
	return res;
cancel:
	res = APPERR_CANCELLED;
	goto fail;
}

Result http::ResumableDownload::setup_handle(const char *url)
{
	Result res;

	/* No system or custom proxy. Never send API authentication over plaintext. */
	if (strncmp(url, "https://", 8)) return APPERR_NOSUPPORT;
	if(R_FAILED(res = httpcOpenContext(&this->hctx, this->method, url, 0)))
		return res;

	if(hscert_der_bin_size && strncmp(url, "https:", 6) == 0)
		TRYJ(httpcSelectRootCertChain(&this->hctx, hscert_chain));

	TRYJ(httpcAddRequestHeaderField(&this->hctx, "User-Agent", USER_AGENT " O3DS-fork/0.1"));
	if(this->flags & http::ResumableDownload::flag_auth)
	{
		if (!o3ds::session::permitted(url)) {
			res = APPERR_NOSUPPORT;
			goto fail;
		}
		TRYJ(httpcAddRequestHeaderField(&hctx, "X-Auth-User", o3ds::session::user));
		TRYJ(httpcAddRequestHeaderField(&hctx, "X-Auth-Password", o3ds::session::secret));
	}
#if 0
	if(this->flags & http::ResumableDownload::flag_device_auth)
	{
	}
#endif
	if(this->postdataPtr && this->postdataLen)
		TRYJ(httpcAddPostDataRaw(&this->hctx, (const u32 *) this->postdataPtr, this->postdataLen));
	/* we start from downloadedSize; 0 initially and it increments after the second execute_once() */
	if(this->downloadedSize != 0)
	{
		std::string val = "bytes=" + std::to_string(this->downloadedSize) + "-";
		TRYJ(httpcAddRequestHeaderField(&this->hctx, "Range", val.c_str()));
	}

	this->flags |= http::ResumableDownload::flag_active;
	return 0;
fail:
	this->close_handle();
	return res;
}

void http::ResumableDownload::abort()
{
	this->flags |= http::ResumableDownload::flag_exit;
	if(this->flags & http::ResumableDownload::flag_active)
		httpcCancelConnection(&this->hctx);
}

Result http::ResumableDownload::global_init()
{
	/* initialize with 1MiB of memory */
	Result res = httpcInit(1024 * 1024);
	if (R_FAILED(res)) return res;

	if (hscert_der_bin_size == 0) {
		return 0;
	}

	res = httpcCreateRootCertChain(&hscert_chain);
	if (R_FAILED(res)) return res;

	return httpcRootCertChainAddCert(hscert_chain, hscert_der_bin, hscert_der_bin_size, NULL);
}

void http::ResumableDownload::backend_global_deinit()
{
	if (hscert_chain) httpcDestroyRootCertChain(hscert_chain);
	hscert_chain = 0;
	httpcExit();
}

#endif
