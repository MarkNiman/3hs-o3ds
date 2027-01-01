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

#include "next.hh"

//!!!DELETE
#include <log.hh>

#include <ui/image_provider/hsapi_icon_loader.hh>
#include <widgets/meta.hh>
#include <ui/icongrid.hh>
#include <ui/list.hh>
#include <ui/base.hh>

#include <algorithm>
#include <ctype.h>

#include "installgui.hh"
#include "extmeta.hh"
#include "hsapi.hh"
#include "mng.hh"
#include "queue.hh"
#include "panic.hh"


hsapi::hcid next::sel_cat(size_t *cursor)
{
	panic_assert(hsapi::categories().size() > *cursor, "invalid cursor position");
	using list_t = ui::List<hsapi::Category>;

	ui::prev_desc desc = ui::set_desc(str::select_cat);
	auto focus = ui::set_focus(ui::focus::shown, ui::focus::shown);
	hsapi::hcid ret = next_cat_exit;

	ui::I18NEnabledRenderQueue queue;

	ui::CatMeta *meta;
	list_t *list;

	static std::vector<hsapi::Category> sorted_categories;
	if(sorted_categories.size() == 0)
		hsapi::sorted_categories(sorted_categories);

	ui::builder<ui::CatMeta>(ui::Screen::bottom, sorted_categories[*cursor])
		.add_to(&meta, queue);

	ui::builder<list_t>(ui::Screen::top, &sorted_categories)
		.to_string([](const hsapi::Category& cat) -> std::string { return cat.disp; })
		.when_select([&ret](list_t *self, size_t i, u32 kDown) -> bool {
			ret = self->at(i).id;
			if(kDown & KEY_START)
				ret = next_cat_exit;
			return false;
		})
		.when_change([meta](list_t *self, size_t i) -> void {
			meta->set_cat(self->at(i));
		})
		.buttons(KEY_START)
		.x(5.0f).y(25.0f)
		.add_to(&list, queue);

	if(cursor != nullptr) list->set_pos(*cursor);
	queue.render_finite();
	if(cursor != nullptr) *cursor = list->get_pos();

	ui::set_focus(focus);
	ui::set_desc(desc);
	return ret;
}

hsapi::hcid next::sel_sub(hsapi::hcid cat_id, size_t *cursor)
{
	using list_t = ui::List<hsapi::Subcategory>;

	const hsapi::Category& cat = hsapi::category(cat_id);

	ui::prev_desc desc = ui::set_desc(str::select_subcat);
	auto focus = ui::set_focus(ui::focus::shown, ui::focus::shown);
	hsapi::hcid ret = next_sub_back;

	ui::I18NEnabledRenderQueue queue;

	ui::SubMeta *meta;
	list_t *list;

	panic_assert(cat.subcategories.size() > *cursor, "invalid cursor position");

	std::vector<hsapi::Subcategory> subcats;
	for(auto it = cat.subcategories.begin(); it != cat.subcategories.end(); ++it)
		subcats.push_back(it->second);

	ui::builder<ui::SubMeta>(ui::Screen::bottom, subcats[*cursor])
		.add_to(&meta, queue);

	ui::builder<list_t>(ui::Screen::top, &subcats)
		.to_string([](const hsapi::Subcategory& scat) -> std::string { return scat.disp; })
		.when_select([&ret](list_t *self, size_t i, u32 kDown) -> bool {
			ret = self->at(i).id;
			if(kDown & KEY_B) ret = next_sub_back;
			if(kDown & KEY_START) ret = next_sub_exit;
			return false;
		})
		.when_change([meta](list_t *self, size_t i) -> void {
			meta->set_sub(self->at(i));
		})
		.buttons(KEY_B | KEY_START)
		.x(5.0f).y(25.0f)
		.add_to(&list, queue);

	if(cursor != nullptr)
		list->set_pos(*cursor);

	if(ISET_GOTO_REGION)
	{
		const char *scname;
		switch(ctr::mng::get_system_region())
		{
		case CFG_REGION_AUS: scname = "australia"; break;
		case CFG_REGION_EUR: scname = "europe"; break;
		case CFG_REGION_CHN: scname = "china"; break;
		case CFG_REGION_JPN: scname = "japan"; break;
		case CFG_REGION_KOR: scname = "korea"; break;
		case CFG_REGION_TWN: scname = "taiwan"; break;
		case CFG_REGION_USA: scname = "north-america"; break;
		default: scname = NULL; break;
		}
		if(scname)
		{
			auto cat = std::find_if(subcats.begin(), subcats.end(), [scname](const hsapi::Subcategory& sc) -> bool { return sc.name == scname; });
			if(cat != subcats.end())
			{
				list->set_pos(std::distance(subcats.begin(), cat));
				meta->set_sub(*cat);
			}
		}
	}
	queue.render_finite();
	if(cursor != nullptr) *cursor = list->get_pos();

	ui::set_focus(focus);
	ui::set_desc(desc);
	return ret;
}

template <typename T>
using sort_callback = bool (*) (T& a, T& b);

static bool string_case_cmp(const std::string& a, const std::string& b, bool lt)
{
	for(size_t i = 0; i < a.size() && i < b.size(); ++i)
	{
		char cha = tolower(a[i]), chb = tolower(b[i]);
		if(cha == chb) continue;
		return lt ? cha < chb : cha > chb;
	}
	return lt ? a.size() < b.size() : a.size() > b.size();
}

static bool sort_alpha_desc(const hsapi::PartialTitle& a, const hsapi::PartialTitle& b) { return string_case_cmp(a.name, b.name, false); }
static bool sort_tid_desc(const hsapi::PartialTitle& a, const hsapi::PartialTitle& b) { return a.tid > b.tid; }
static bool sort_size_desc(const hsapi::PartialTitle& a, const hsapi::PartialTitle& b) { return a.size > b.size; }
static bool sort_downloads_desc(const hsapi::PartialTitle& a, const hsapi::PartialTitle& b) { return a.dlCount > b.dlCount; }
static bool sort_id_desc(const hsapi::PartialTitle& a, const hsapi::PartialTitle& b) { return a.id > b.id; }

static bool sort_alpha_asc(const hsapi::PartialTitle& a, const hsapi::PartialTitle& b) { return string_case_cmp(a.name, b.name, true); }
static bool sort_tid_asc(const hsapi::PartialTitle& a, const hsapi::PartialTitle& b) { return a.tid < b.tid; }
static bool sort_size_asc(const hsapi::PartialTitle& a, const hsapi::PartialTitle& b) { return a.size < b.size; }
static bool sort_downloads_asc(const hsapi::PartialTitle& a, const hsapi::PartialTitle& b) { return a.dlCount < b.dlCount; }
static bool sort_id_asc(const hsapi::PartialTitle& a, const hsapi::PartialTitle& b) { return a.id < b.id; }

static sort_callback<const hsapi::PartialTitle> get_sort_callback(SortDirection dir, SortMethod method)
{
	if (method == SortMethod::none)
		return nullptr;

	switch(dir)
	{
	case SortDirection::ascending:
		switch(method)
		{
		case SortMethod::alpha: return sort_alpha_asc;
		case SortMethod::tid: return sort_tid_asc;
		case SortMethod::size: return sort_size_asc;
		case SortMethod::downloads: return sort_downloads_asc;
		case SortMethod::id: return sort_id_asc;
		case SortMethod::none:
		default:
			return nullptr;
		}
		break;
	case SortDirection::descending:
		switch(method)
		{
		case SortMethod::alpha: return sort_alpha_desc;
		case SortMethod::tid: return sort_tid_desc;
		case SortMethod::size: return sort_size_desc;
		case SortMethod::downloads: return sort_downloads_desc;
		case SortMethod::id: return sort_id_desc;
		case SortMethod::none:
		default:
			return nullptr;
		}
		break;
	}
	/* how does this happen?! all i know is it does */
	settings::fix_sort();
	return sort_alpha_asc;
//	panic("invalid sort method/direction");
}

hsapi::hid next::sel_icon_title(std::vector<hsapi::PartialTitle>& titles, struct icon_title_reent *reent)
{
	IconGridType *grid;
	ui::TitleMeta *meta;

	SortDirection sortd = SETTING_DEFAULT_SORTDIRECTION;
	SortMethod sortm = SETTING_DEFAULT_SORTMETHOD;

	/* load reent state */

	if (reent && reent->do_reent) {
		sortd = reent->dir;
		sortm = reent->sortm;
	}

	auto sort_if_icon = [&grid, &meta, &sortd, &sortm]() -> void {
		auto base_sort_cb = get_sort_callback(sortd, sortm);

		if (base_sort_cb) {
			auto sort_cb = [&base_sort_cb](const ImageType& one, const ImageType &two) -> bool {
				return base_sort_cb(*one.data(), *two.data());
			};

			grid->sort(sort_cb);
			meta->set_title(*grid->get_state().images[0].data());
		}
	};

	hsapi::hid ret = next_title_back;
	ui::prev_desc desc = ui::set_desc(str::select_title);
	auto focus = ui::set_focus(ui::focus::shown, ui::focus::shown);

	/* build the ui */

	ui::I18NEnabledRenderQueue queue;

	ui::ThemeImage loading_img(ui::theme::icon_loading_image);

	ui::builder<ui::TitleMeta>(ui::Screen::bottom, titles[0])
		.add_to(&meta, queue);

	ui::builder<IconGridType>(ui::Screen::top)
		.x(20.0f)
		.y(40.0f)
		.load_rowcount(15)
		.row_keep_threshold(8)
		.on_load_more([](IconGridType *grid, size_t image_start, size_t count) -> bool {
			grid->get_icon_iface().queue_batch(std::make_tuple(image_start, count), true);
			return true;
		})
		.on_unload([](IconGridType *grid, size_t image_start, size_t count) -> bool {
			grid->get_icon_iface().queue_batch(std::make_tuple(image_start, count), false);
			return true;
		})
		.on_item_action([&ret](IconGridType *grid, size_t i, u32 keys) -> bool {
			const hsapi::PartialTitle* my_title = grid->get_state().images[i].data();
			if(keys & KEY_A)          ret = my_title->id;
			else if(keys & KEY_B)     ret = next_title_back;
			else if(keys & KEY_START) ret = next_title_exit;
			else if(keys & KEY_X) {
				return true;
			}
			else if(keys & KEY_Y)
			{
				ui::RenderQueue::global()->render_and_then([my_title]() -> void {
					queue_add(my_title->id);
				});
				return true;
			}
			return false;
		})
		.on_selection_changed([&meta](IconGridType *grid, size_t i) -> void {
			meta->set_title(*grid->get_state().images[i].data());
		})
		.buttons(KEY_B | KEY_X | KEY_Y | KEY_START)
		.automatically_arranged()
		.selection()
		.icon_dimensions(48)
		.add_to(&grid, queue);

	grid->get_icon_iface().set_loading_image(&loading_img);

	/* import icongrid state if applicable */

	if (reent && reent->do_reent) { /* reent, just import icongrid state */
		grid->get_state() = std::move(reent->grid_state);
	} else { /* not a reent, load from scratch */
		/* add all titles, but do not queue all icons to be loaded yet */
		for (hsapi::PartialTitle& title : titles)
		{
			grid->emplace_back(&title);
		}

		sort_if_icon();
	}

	grid->maybe_load_more();

	/* add sort callbacks */

	ui::builder<ui::ButtonCallback>(ui::Screen::top, KEY_L)
		.when_kdown([&sortm, &sort_if_icon](u32) -> bool {
			ui::RenderQueue::global()->render_and_then([&sortm, &sort_if_icon]() -> void {
				SortMethod prev_sortm = sortm;
				sortm = settings::sort_switch(sortm);
				if (prev_sortm != sortm)
					sort_if_icon();
			});
			return true;
		}).add_to(queue);

	ui::builder<ui::ButtonCallback>(ui::Screen::top, KEY_R)
		.when_kdown([&sortd, &sort_if_icon](u32) -> bool {
			ui::RenderQueue::global()->render_and_then([&sortd, &sort_if_icon]() -> void {
			sortd = sortd == SortDirection::ascending ? SortDirection::descending : SortDirection::ascending;
			sort_if_icon();
		});
		return true;
	}).add_to(queue);

	/* render */

	u8 statusflags = ui::make_status_line_clear();

	queue.render_finite();

	grid->kill_icon_iface();

	ui::restore_status_line(statusflags);

	/* save reent state, if applicable */

	if (reent) {
		reent->sortm = sortm;
		reent->dir = sortd;
		reent->grid_state = std::move(grid->get_state());
	}

	ui::set_focus(focus);
	ui::set_desc(desc);

	return ret;
}

hsapi::hid next::sel_list_title(std::vector<hsapi::PartialTitle>& titles, struct list_title_reent *reent)
{
	using list_t = ui::List<hsapi::PartialTitle>;

	SortDirection dir = SETTING_DEFAULT_SORTDIRECTION;
	SortMethod sortm = SETTING_DEFAULT_SORTMETHOD;

	static auto sort_if = [&titles, &sortm, &dir]() -> void {
		sort_callback<const hsapi::PartialTitle> sort_cb = get_sort_callback(dir, sortm);
		if (sort_cb != nullptr)
			std::sort(titles.begin(), titles.end(), sort_cb);
	};

	ui::prev_desc desc = ui::set_desc(str::select_title);
	auto focus = ui::set_focus(ui::focus::shown, ui::focus::shown);
	hsapi::hid ret = next_title_back;

	size_t cursor = 0;

	if (reent && reent->do_reent)
	{
		/* we need to copy the state */
		dir = reent->dir;
		sortm = reent->sortm;
		cursor = reent->cursor;
	}
	else
		sort_if();

	panic_assert(titles.size() > cursor, "invalid cursor position");

	ui::I18NEnabledRenderQueue queue;

	ui::TitleMeta *meta = nullptr;
	list_t *list = nullptr;

	ui::builder<ui::TitleMeta>(ui::Screen::bottom, titles[cursor])
		.add_to(&meta, queue);

	static auto apply_sort = [&titles, &sortm, &dir, &list, &meta]() -> void {
		sort_if();
		list->update();
		list->set_pos(0);
		meta->set_title(titles[0]);
	};

	ui::builder<list_t>(ui::Screen::top, &titles)
		.to_string([](const hsapi::PartialTitle& title) -> std::string { return hsapi::title_name(title); })
		.when_select([&ret](list_t *self, size_t i, u32 kDown) -> bool {
			ret = self->at(i).id;
			if(kDown & KEY_B) ret = next_title_back;
			if(kDown & KEY_START) ret = next_title_exit;
			if(kDown & KEY_X) {
				return true;
			}
			if(kDown & KEY_Y)
			{
				ui::RenderQueue::global()->render_and_then([ret]() -> void {
					queue_add(ret);
				});
				return true;
			}
			return false;
		})
		.when_change([meta](list_t *self, size_t i) -> void {
			meta->set_title(self->at(i));
		})
		.buttons(KEY_B | KEY_X | KEY_Y | KEY_START)
		.x(5.0f).y(25.0f)
		.add_to(&list, queue);

	ui::builder<ui::ButtonCallback>(ui::Screen::top, KEY_L)
		.when_kdown([&sortm](u32) -> bool {
			ui::RenderQueue::global()->render_and_then([&sortm]() -> void {
				SortMethod prev_sortm = sortm;
				sortm = settings::sort_switch();
				if (prev_sortm != sortm)
					apply_sort();
			});
			return true;
		}).add_to(queue);

	ui::builder<ui::ButtonCallback>(ui::Screen::top, KEY_R)
		.when_kdown([&dir](u32) -> bool {
			ui::RenderQueue::global()->render_and_then([&dir]() -> void {
				dir = dir == SortDirection::ascending ? SortDirection::descending : SortDirection::ascending;
				apply_sort();
			});
			return true;
		}).add_to(queue);

	list->set_pos(cursor);
	queue.render_finite();

	/* we always want to store into rdata */
	if(reent)
	{
		reent->cursor = list->get_pos();
		reent->sortm = sortm;
		reent->dir = dir;
	}

	ui::set_focus(focus);
	ui::set_desc(desc);
	return ret;
}

void next::maybe_sel_list_title(std::vector<hsapi::PartialTitle>& titles)
{
	next::list_title_reent reent {};

	do {
		hsapi::hid id = next::sel_list_title(titles, &reent);
		reent.do_reent = true;

		if(id == next_title_exit || id == next_title_back)
			break;

		hsapi::Title meta;

		if (show_extmeta_lazy(titles, id, meta))
			install::gui::hs_cia(meta);
	} while (true);
}

void next::maybe_sel_icon_title(std::vector<hsapi::PartialTitle>& titles)
{
	next::icon_title_reent reent {};

	do {
		hsapi::hid id = next::sel_icon_title(titles, &reent);
		reent.do_reent = true;

		if (id == next_title_exit || id == next_title_back)
			break;

		hsapi::Title meta;

		if (show_extmeta_lazy(titles, id, meta))
			install::gui::hs_cia(meta);
	} while (true);
}
