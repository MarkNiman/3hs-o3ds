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

#include <widgets/meta.hh>
#include <theme_preview.hh>

void ui::MetaBase::insert_pair(std::string val, str::type label, bool right, std::function<void(ui::Text *, lang::type)> i18n_update) {
	ui::builder<ui::Text> valbuilder(this->screen, val);
	ui::builder<ui::Text> labelbuilder(this->screen, label);

	if (i18n_update)
		valbuilder.manual_i18n_update(i18n_update);

	if (right) {
		ui::Text *nval = nullptr, *nlabel = nullptr;
		valbuilder
			.y(valtext->get_y())
			.right(valtext->width() > valtitle->width() ? valtext : valtitle, 10.0f)
			.add_to(&nval, this->queue);

		labelbuilder
			.size(0.45f)
			.x(this->queue.back()->get_x())
			.under(this->queue.back(), -1.0f)
			.add_to(&nlabel, this->queue);

		this->valtext = nval;
		this->valtitle = nlabel;
	} else {
		valbuilder
			.x(this->get_x());

		if (this->next_under == nullptr) {
			valbuilder.y(this->get_y() + this->pair_start_y_off);
		} else {
			valbuilder.under(next_under, 1.0f);
		}

		valbuilder
			.scroll()
			.add_to(&valtext, this->queue);

		labelbuilder
			.size(0.45f)
			.x(this->get_x())
			.under(valtext, -1.0f)
			.add_to(&valtitle, this->queue);

		next_under = valtitle;
	}
}

/* CatMeta */

static void clip_q(ui::I18NEnabledRenderQueue &q, float base_x, float base_y, float size = 0.65f)
{
	float totalHeight = base_y;
	for(ui::BaseWidget *wid : q.bot) {
		if (wid->get_x() == base_x)
			totalHeight += wid->height();
	}
	if(totalHeight > 210.0f)
	{
		ui::Text *prev = nullptr;
		/* everything needs to be smaller...
		 * required on KOR where everything is a tad larger */
		for(std::list<ui::BaseWidget *>::iterator it = q.bot.begin(); it != q.bot.end(); ++it)
		{
			ui::Text *cur = (ui::Text *) *it;
			cur->resize(size - 0.10f, size - 0.10f);
			++it;
			ui::Text *label = (ui::Text *) *it;
			label->resize(size - 0.25f, size - 0.25f);
			if(prev)
				cur->set_y(ui::under(prev, cur, -2.5f));
			label->set_y(ui::under(cur, label, -3.5f));
			prev = label;
		}
	}
}

void ui::CatMeta::setup(const hsapi::Category& cat)
{ this->set_cat(cat); }

void ui::CatMeta::set_cat(const hsapi::Category& cat)
{
	this->reset(cat.meta);

	this->insert_pair(cat.disp, str::name);
	this->insert_pair(ui::human_readable_size_block(this->size), str::size, false,
		[this](ui::Text *t, lang::type) -> void {
			t->set_text(ui::human_readable_size_block(this->size));
		}
	);
	this->insert_pair(std::to_string(cat.meta.num_titles), str::total_titles);
	this->insert_pair(cat.desc, str::description);
	clip_q(this->queue, this->get_x(), this->get_y());
}

bool ui::CatMeta::render(ui::Keys& keys)
{
	return this->queue.render_screen(keys, this->screen);
}

float ui::CatMeta::width()
{ return 0.0f; } /* fullscreen */

float ui::CatMeta::height()
{ return 0.0f; } /* fullscreen */

float ui::CatMeta::get_y()
{ return 10.0f; }

float ui::CatMeta::get_x()
{ return 10.0f; }

/* SubMeta */

void ui::SubMeta::setup(const hsapi::Subcategory& sub)
{ this->set_sub(sub); }

void ui::SubMeta::set_sub(const hsapi::Subcategory& sub)
{
	this->reset(sub.meta);

	this->insert_pair(sub.disp, str::name);
	this->insert_pair(human_readable_size_block(this->size), str::size, false,
		[this](ui::Text *t, lang::type) -> void {
			t->set_text(ui::human_readable_size_block(this->size));
		}
	);
	this->insert_pair(sub.parent->disp, str::category);
	this->insert_pair(std::to_string(sub.meta.num_titles), str::total_titles);
	this->insert_pair(sub.desc, str::description);
	clip_q(this->queue, this->get_x(), this->get_y());
}

bool ui::SubMeta::render(ui::Keys& keys)
{
	return this->queue.render_screen(keys, this->screen);
}

float ui::SubMeta::width()
{ return 0.0f; } /* fullscreen */

float ui::SubMeta::height()
{ return 0.0f; } /* fullscreen */

float ui::SubMeta::get_y()
{ return 10.0f; }

float ui::SubMeta::get_x()
{ return 10.0f; }

/* TitleMeta */

template <typename T>
void ui::TitleMeta::setup_with_title(const T& meta)
{
	this->reset(meta);

	this->cur_id = meta.id;

	/* only applies to themes */
	if(!this->disable_theme_preview && hsapi::category(meta.category_id).name == THEMES_CATEGORY)
	{
		/* Button hint preview theme */
		ui::builder<ui::Text>(ui::Screen::bottom, str::hint_preview_theme)
			.x(this->get_x())
			.y(this->get_y())
			.size(0.4f)
			.add_to(queue);

		this->pair_start_y_off = queue.back()->height();

		hsapi::hid id = meta.id;

		ui::builder<ui::ButtonCallback>(ui::Screen::bottom, KEY_X)
			.when_kdown([this](u32) -> bool { ui::RenderQueue::global()->render_and_then([this]() -> void {
					theme_preview(this->cur_id);
				}); return true; })
			.add_to(queue);
	}

	this->insert_pair(meta.name, str::name);
	this->insert_pair(hsapi::format_category_and_subcategory(meta.category_id, meta.subcategory_ids), str::category);
	if (meta.platformType != hsapi::ContentPlatform::NTR) {
		this->insert_pair(meta.tid.to_string(), str::tid);
	}

	this->insert_pair(std::to_string(meta.id), str::landing_id);
	this->insert_pair(meta.platformType == hsapi::ContentPlatform::CTR ? "3DS" : "DS", str::platform, true);

	if (hsapi::category(meta.category_id).name == "virtual-console") {
		this->insert_pair(hsapi::short_vc_type(meta), str::virtual_console_type, true);
	}

	this->insert_pair(ui::human_readable_size_block(meta.size), str::size, false,
		[this](ui::Text *t, lang::type) -> void {
			t->set_text(ui::human_readable_size_block(this->size));
		}
	);
	clip_q(this->queue, this->get_x(), this->get_y());
}

void ui::TitleMeta::setup(const hsapi::PartialTitle& meta, bool disable_theme_preview) {
	this->disable_theme_preview = disable_theme_preview;
	this->setup_with_title<hsapi::PartialTitle>(meta);
}
void ui::TitleMeta::set_title(const hsapi::PartialTitle& meta) {
	this->setup_with_title<hsapi::PartialTitle>(meta);
}
void ui::TitleMeta::setup(const hsapi::Title& meta, bool disable_theme_preview) {
	this->disable_theme_preview = disable_theme_preview;
	this->setup_with_title<hsapi::Title>(meta);
}

void ui::TitleMeta::set_title(const hsapi::Title& meta) {
	this->setup_with_title<hsapi::Title>(meta);
}

bool ui::TitleMeta::render(ui::Keys& keys)
{
	return this->queue.render_screen(keys, this->screen);
}

float ui::TitleMeta::width()
{ return 0.0f; } /* fullscreen */

float ui::TitleMeta::height()
{ return 0.0f; } /* fullscreen */

float ui::TitleMeta::get_y()
{ return 10.0f; }

float ui::TitleMeta::get_x()
{ return 10.0f; }

