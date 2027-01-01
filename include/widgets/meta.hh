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

#ifndef inc_ui_widgets_meta_hh
#define inc_ui_widgets_meta_hh

#include <ui/base.hh>
#include "hsapi.hh"

namespace ui
{
	class MetaBase : public ui::BaseWidget
	{ UI_WIDGET("MetaBase")
	public:
		MetaBase(ui::Screen s) : ui::BaseWidget (s) {}

	protected:
		template <typename T>
		void reset(const T& src) {
			this->next_under = this->valtext = this->valtitle = nullptr;
			this->queue.clear();
			this->size = src.size;
		}
		void insert_pair(std::string val, str::type label, bool right = false, std::function<void(ui::Text *, lang::type)> i18n_update = {});

		ui::I18NEnabledRenderQueue queue;
		u64 size;

		ui::BaseWidget *parent = nullptr;
		ui::Text *next_under = nullptr, *valtext = nullptr, *valtitle = nullptr;
		float pair_start_y_off = 0.0f;
	};

	class CatMeta : public MetaBase
	{
	public:
		CatMeta(ui::Screen s) : MetaBase(s) {}
		void setup(const hsapi::Category& cat);

		void set_cat(const hsapi::Category& cat);

		float get_x() override;
		float get_y() override;

		bool render(ui::Keys& keys) override;
		float height() override;
		float width() override;
	};

	class SubMeta : public MetaBase
	{
	public:
		SubMeta(ui::Screen s) : MetaBase(s) {}

		void setup(const hsapi::Subcategory& sub);

		void set_sub(const hsapi::Subcategory& sub);

		float get_x() override;
		float get_y() override;

		bool render(ui::Keys& keys) override;
		float height() override;
		float width() override;
	};

	class TitleMeta : public MetaBase
	{
	public:
		TitleMeta(ui::Screen s) : MetaBase(s) {}

		void setup(const hsapi::PartialTitle& meta, bool disable_theme_preview = false);
		void setup(const hsapi::Title& meta, bool disable_theme_preview = false);

		void set_title(const hsapi::PartialTitle& meta);
		void set_title(const hsapi::Title& meta);

		float get_x() override;
		float get_y() override;

		bool render(ui::Keys& keys) override;
		float height() override;
		float width() override;


	private:

		template <typename T>
		void setup_with_title(const T&);
		hsapi::hid cur_id;
		bool disable_theme_preview;


	};
}

#endif

