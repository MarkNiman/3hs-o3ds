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

#include <algorithm>

#include <optional>
#include <widgets/meta.hh>
#include <ui/base.hh>

#include "theme_preview.hh"
#include "extmeta.hh"
#include "thread.hh"
#include "hsapi.hh"
#include "queue.hh"
#include "panic.hh"
#include "i18n.hh"
#include "log.hh"
#include "ui/image.hh"

enum class extmeta_return { yes, no, none };

/* don't call with exmeta_return::none */
constexpr static bool to_bool(extmeta_return r)
{
	return r == extmeta_return::yes;
}

template <typename TTitle = hsapi::PartialTitle>
static extmeta_return extmeta(ui::I18NEnabledRenderQueue& queue, const TTitle& base, const std::string& version_s, const std::string& prodcode_s, std::optional<hsapi::TitleIcon> icon = std::nullopt)
{
	static ui::ThemeImage loading_image(ui::theme::icon_loading_image);
	extmeta_return ret = extmeta_return::none;
	ui::Text *press_to_install;
	ui::Text *prodcode;
	ui::Text *version;

	ui::builder<ui::Text>(ui::Screen::top, str::press_to_install)
		.size(0.42f, 0.42f)
		.x(ui::layout::center_x)
		.wrap()
		.add_to(&press_to_install, queue);
	press_to_install->set_y(ui::dimensions::height - press_to_install->height() - 10.0f);

	ui::Image *icon_img = nullptr;

	if (icon.has_value()) {
		/* stbi__gif is like 0x8800+ bytes, won't fit in the main thread stack */
		ctr::thread<const hsapi::TitleIcon&, ui::Image **> img_load_th([](const hsapi::TitleIcon& icon_src, ui::Image **out_img) -> void {
			*out_img = ui::load_image(icon_src.image_data.data(), icon_src.image_data.size());
		} , -1, *icon, &icon_img);

		img_load_th.join();
	}

	ui::ImageWidget *icon_wid = nullptr;

	ui::builder<ui::ImageWidget>(ui::Screen::top, icon_img ? icon_img : &loading_image)
		.x(9.0f)
		.y(25.0f)
		.add_to(&icon_wid, queue);

	/***
	 * [icon] name (wrapped)
	 * alt_name (maybe) (wrapped)
	 * virtual console type (maybe)
	 * category -> subcategory
	 *
	 * "Press a to install, b to not"
	 * =======================
	 * version     prod
	 * tid
	 * size
	 * landing id
	 ***/

	/* name */
	ui::builder<ui::Text>(ui::Screen::top, base.name)
		.right(queue.back(), 10.0f)
		.y(25.0f)
		// if this overflows to the point where it overlaps with
		// STRING(press_to_install) we're pretty fucked, but i
		// don't think we have such titles
		.wrap()
		.add_to(queue);

	ui::Text *alt_text = nullptr;
	ui::Text *alt_text_label = nullptr;
	u32 alt_idx = base.preferred_alt_idx;
	ui::WidgetGroup under_alt;

	ui::BaseWidget *next_under = icon_wid;
	bool under_icon_placed = false;

	/* alternative name */
	if(base.alt.size())
	{
		auto alt_label_builder =
			base.alt_names.size() > 1 ?
				ui::builder<ui::Text>(ui::Screen::top, PSTRING(alt_name_n_of_n, alt_idx + 1, base.alt_names.size())) :
				ui::builder<ui::Text>(ui::Screen::top, str::alt_name);

		ui::builder<ui::Text>(ui::Screen::top, base.alt)
			.x(9.0f)
			.under(next_under, under_icon_placed ? 1.0f : 10.0f)
			.wrap()
			.add_to(&alt_text, queue);

		under_icon_placed = true;

		alt_label_builder
			.size(0.45f)
			.x(9.0f)
			.under(queue.back(), -1.0f)
			.add_to(&alt_text_label, queue);
		queue.group_last(under_alt);

		next_under = alt_text_label;
	}

	/* virtual console type */
	const char *vc_type;
	switch((base.flags >> hsapi::VCType::shift) & hsapi::VCType::mask)
	{
	case hsapi::VCType::gb: vc_type = "Game Boy"; break;
	case hsapi::VCType::gbc: vc_type = "Game Boy Color"; break;
	case hsapi::VCType::gba: vc_type = "Game Boy Advance"; break;
	case hsapi::VCType::nes: vc_type = hsapi::title_in_scat(base, REGION_JAPAN) ? "Famicom" : "Nintendo Entertainment System"; break;
	case hsapi::VCType::snes: vc_type = hsapi::title_in_scat(base, REGION_JAPAN) ? "Super Famicom" : "Super Nintendo Entertainment System"; break;
	case hsapi::VCType::gamegear: vc_type = "Game Gear"; break;
	case hsapi::VCType::pcengine: vc_type = hsapi::title_in_scat(base, REGION_USA) ? "TurboGrafx-16" : "PC Engine"; break;
	case hsapi::VCType::none:
	default:
		vc_type = nullptr;
	}


	if(vc_type)
	{
		ui::builder<ui::Text>(ui::Screen::top, vc_type)
			.x(9.0f)
			.under(next_under, under_icon_placed ? 1.0f : 10.0f)
			.wrap()
			.add_to(queue);
		queue.group_last(under_alt);
		ui::Text *vc_type_label = nullptr;
		ui::builder<ui::Text>(ui::Screen::top, str::virtual_console_type)
			.size(0.45f)
			.x(9.0f)
			.under(queue.back(), -1.0f)
			.add_to(&vc_type_label, queue);
		queue.group_last(under_alt);
		next_under = vc_type_label;
	}

	/* category -> subcategory */
	// on the bottom screen there are cases where this overflows,
	// but i don't think that can happen on the top screen since it's a bit bigger
	ui::builder<ui::Text>(ui::Screen::top, hsapi::format_category_and_subcategory(base.category_id, base.subcategory_ids))
		.x(9.0f)
		.under(next_under, under_icon_placed ? 1.0f : 10.0f)
		.add_to(queue);
	queue.group_last(under_alt);
	ui::builder<ui::Text>(ui::Screen::top, str::category)
		.size(0.45f)
		.x(9.0f)
		.under(queue.back(), -1.0f)
		.add_to(queue);
	queue.group_last(under_alt);

	/* Button hint add to queue */
	ui::builder<ui::Text>(ui::Screen::bottom, str::hint_add_queue)
		.x(9.0f).y(7.0f)
		.size(0.4f)
		.add_to(queue);

	/* only applies to themes */
	if(hsapi::category(base.category_id).name == THEMES_CATEGORY)
	{
		/* Button hint preview theme */
		ui::builder<ui::Text>(ui::Screen::bottom, str::hint_preview_theme)
			.right(queue.back(), 5.0f).y(7.0f)
			.size(0.4f)
			.add_to(queue);

		ui::builder<ui::ButtonCallback>(ui::Screen::top, KEY_X)
			.when_kdown([&base](u32) -> bool { ui::RenderQueue::global()->render_and_then([&base]() -> void {
					theme_preview((hsapi::hid)base.id);
				}); return true; })
			.add_to(queue);
	}

	/* version */
	ui::builder<ui::Text>(ui::Screen::bottom, version_s)
		.x(9.0f)
		.y(20.0f)
		.add_to(&version, queue);
	ui::builder<ui::Text>(ui::Screen::bottom, base.platformType == hsapi::ContentPlatform::CTR ? str::version : str::revision)
		.size(0.45f)
		.x(9.0f)
		.under(queue.back(), -1.0f)
		.add_to(queue);

	/* product code */
	ui::builder<ui::Text>(ui::Screen::bottom, prodcode_s)
		.x(150.0f)
		.align_y(version)
		.add_to(&prodcode, queue);
	ui::builder<ui::Text>(ui::Screen::bottom, str::prodcode)
		.size(0.45f)
		.x(150.0f)
		.under(queue.back(), -1.0f)
		.add_to(queue);

	hsapi::hsize title_size = base.size;

	/* size */
	ui::builder<ui::Text>(ui::Screen::bottom, ui::human_readable_size_block<hsapi::hsize>(title_size))
		.manual_i18n_update([title_size](ui::Text *t, lang::type) -> void {
			t->set_text(ui::human_readable_size_block<hsapi::hsize>(title_size));
		})
		.x(9.0f)
		.under(queue.back(), 1.0f)
		.add_to(queue);
	ui::builder<ui::Text>(ui::Screen::bottom, str::size)
		.size(0.45f)
		.x(9.0f)
		.under(queue.back(), -1.0f)
		.add_to(queue);

	if (base.platformType != hsapi::ContentPlatform::NTR) {
		/* title id */
		ui::builder<ui::Text>(ui::Screen::bottom, base.tid.to_string())
			.x(9.0f)
			.under(queue.back(), 1.0f)
			.add_to(queue);
		ui::builder<ui::Text>(ui::Screen::bottom, str::tid)
			.size(0.45f)
			.x(9.0f)
			.under(queue.back(), -1.0f)
			.add_to(queue);
	}

	/* landing id */
	ui::Text *id_val, *id_label;
	ui::builder<ui::Text>(ui::Screen::bottom, std::to_string(base.id))
		.x(9.0f)
		.under(queue.back(), 1.0f)
		.add_to(&id_val, queue);
	ui::builder<ui::Text>(ui::Screen::bottom, str::landing_id)
		.size(0.45f)
		.x(9.0f)
		.under(queue.back(), -1.0f)
		.add_to(&id_label, queue);
	ui::builder<ui::Text>(ui::Screen::bottom, base.platformType == hsapi::ContentPlatform::CTR ? "3DS" : "DS")
		.right((id_val->width() > id_label->width() ? id_val : id_label), 10.0f)
		.y(id_val->get_y())
		.add_to(&id_val, queue);
	ui::builder<ui::Text>(ui::Screen::bottom, str::platform)
		.size(0.45f)
		.x(queue.back()->get_x())
		.under(queue.back(), -1.0f)
		.add_to(&id_val, queue);

	/* button actions */

	ui::builder<ui::ButtonCallback>(ui::Screen::top, KEY_B)
		.when_kdown([&ret](u32) -> bool { ret = extmeta_return::no; return false; })
		.add_to(queue);

	ui::builder<ui::ButtonCallback>(ui::Screen::top, KEY_A)
		.when_kdown([&ret](u32) -> bool { ret = extmeta_return::yes; return false; })
		.add_to(queue);

	ui::builder<ui::ButtonCallback>(ui::Screen::top, KEY_Y)
		.when_kdown([&base](u32) -> bool { ui::RenderQueue::global()->render_and_then([&base]() -> void {
				queue_add(base.id, true);
			}); return true; })
		.add_to(queue);

	if (base.alt_names.size() > 1) {
		ui::builder<ui::ButtonCallback>(ui::Screen::top, KEY_DLEFT | KEY_CPAD_LEFT)
			.when_kdown([&base, &alt_idx, &under_alt, alt_text, alt_text_label](u32) -> bool {
				if (alt_idx == 0)
					alt_idx = base.alt_names.size() - 1;
				else --alt_idx;

				alt_text->set_text(base.alt_names[alt_idx]);
				alt_text_label->set_text(PSTRING(alt_name_n_of_n, alt_idx + 1, base.alt_names.size()));
				under_alt.position_under(alt_text, -1.0f, 0.0f);

				return true;
			})
			.add_to(queue);

		ui::builder<ui::ButtonCallback>(ui::Screen::top, KEY_DRIGHT | KEY_CPAD_RIGHT)
			.when_kdown([&base, &alt_idx, &under_alt, alt_text, alt_text_label](u32) -> bool {
				if (alt_idx == base.alt_names.size() - 1)
					alt_idx = 0;
				else ++alt_idx;

				alt_text->set_text(base.alt_names[alt_idx]);
				alt_text_label->set_text(PSTRING(alt_name_n_of_n, alt_idx + 1, base.alt_names.size()));
				under_alt.position_under(alt_text, -1.0f, 0.0f);

				return true;
			})
			.add_to(queue);
	}

	queue.render_finite();
	if (icon_img) {
		delete icon_img;
	}
	return ret;
}

static extmeta_return extmeta(const hsapi::Title& title, std::optional<hsapi::TitleIcon> icon = std::nullopt)
{
	ui::I18NEnabledRenderQueue queue;
	if (icon.has_value())
		return extmeta(queue, title, hsapi::title_version_str(title), title.prod, std::move(*icon));
	else
		return extmeta(queue, title, hsapi::title_version_str(title), title.prod);
}

bool show_extmeta_lazy(const hsapi::PartialTitle& base, hsapi::Title& full)
{
	ui::prev_desc desc = ui::set_desc(str::more_about_content);
	ui::I18NEnabledRenderQueue queue;
	bool ret = true;

	hsapi::hid id = base.id;
	hsapi::TitleIcon icon;
	bool has_icon = false;

	ctr::thread<ui::I18NEnabledRenderQueue&, hsapi::hid, hsapi::Title&, hsapi::TitleIcon&, bool&> th([](ui::I18NEnabledRenderQueue& queue, hsapi::hid id, hsapi::Title& full, hsapi::TitleIcon& icn, bool& has_icon) -> void {
		/* Only force stop the queue if we have something loading */
		if(R_SUCCEEDED(hsapi::title_meta(full, id))) {
			if (R_SUCCEEDED(hsapi::get_icon(icn, id))) {
				has_icon = true;
			}
			queue.signal(ui::RenderQueue::signal_cancel);
		}
	}, -1, queue, (hsapi::hid) id, full, icon, has_icon);


	extmeta_return res = extmeta(queue, base, STRING(loading), STRING(loading));
	/* second thread returned more data */
	if(res == extmeta_return::none)
	{
		dlog("Lazy load finished before choice was made.");
		queue.clear();

		if (has_icon)
			res = extmeta(queue, base,
				hsapi::title_version_str(base),
				full.prod, std::move(icon));
		else
			res = extmeta(queue, base,
				hsapi::title_version_str(base),
				full.prod);
	}
	ret = to_bool(res);

	/* At this point we're done rendering and
	 * waiting for the *fetching* of the full data
	 * and *setting* of the renderqueue callback */
	th.join();

	ui::set_desc(desc);
	return ret;
}

bool show_extmeta_lazy(std::vector<hsapi::PartialTitle>& titles, hsapi::hid id, hsapi::Title& full)
{
	std::vector<hsapi::PartialTitle>::iterator it =
		std::find_if(titles.begin(), titles.end(), [id](const hsapi::PartialTitle& t) -> bool {
			return t.id == id;
		});

	panic_assert(it != titles.end(), "Could not find id in vector");
	return show_extmeta_lazy(*it, full);
}

bool show_extmeta(const hsapi::Title& title)
{
	hsapi::TitleIcon icon;
	ui::prev_desc desc = ui::set_desc(str::more_about_content);

	if (R_FAILED(hsapi::scall(hsapi::get_icon, icon, std::move(title.id)))) {
		icon.image_data.clear();
	}
	bool ret = to_bool(extmeta(title, std::move(icon)));
	ui::set_desc(desc);
	return ret;
}

