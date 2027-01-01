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

#ifndef inc_ui_scroll_bar_hh
#define inc_ui_scroll_bar_hh

#include <ui/base.hh>

namespace ui
{
	class ScrollBar : public ui::BaseWidget
	{ UI_WIDGET("ScrollBar")
	public:
		static constexpr float scrollbar_width = 5.0f;
		static constexpr float scrollbar_bar_min_height = 15.0f;

		float width() override { return ScrollBar::scrollbar_width; }
		float height() override { return this->container_height; }

		float get_x() override { return ui::screen_width(this->screen) - ScrollBar::scrollbar_width - 5.0f; }

		void setup(size_t num_onscreen, size_t num_total)
		{
			this->num_onscreen_items = num_onscreen;
			this->num_total_items = num_total;

			static ui::slot_color_getter getters[] = {
				color_scrollbar
			};
			this->slots = ui::ThemeManager::global()->get_slots(this, "ScrollBar", 1, getters);
		}

		bool render(ui::Keys& keys) override
		{
			if(this->num_total_items > this->num_onscreen_items)
			{
				ui::background_rect(this->screen, this->get_x() - 1.0f, 0.0f, this->z + 0.1f, ui::screen_width(this->screen) - this->get_x() + 1.0f, ui::screen_height());
				C2D_DrawRectSolid(this->get_x(), this->bar_y, this->z + 0.1f, 5.0f, this->bar_h, this->slots.get(0));
			}
			return true;
		}

		void update(size_t num_onscreen, size_t num_total, float container_height, size_t first_visible)
		{
			this->num_onscreen_items = num_onscreen;
			this->num_total_items = num_total;
			this->container_height = container_height;

			this->bar_h = std::max(std::min(((float) this->num_onscreen_items / (float) this->num_total_items) * this->height(), this->height()), scrollbar_bar_min_height);
			this->bar_y = std::min(this->y + ((float) first_visible / (float) this->num_total_items) * this->height(), this->y + this->height() - this->bar_h);
		}

	private:
		ui::SlotManager slots { nullptr };
		size_t num_onscreen_items, num_total_items;

		float container_height; /* container height (not just the bar) */

		float bar_h;            /* scrollbar height */
		float bar_y;            /* scrollbar y */

		UI_CTHEME_GETTER(color_scrollbar, ui::theme::scrollbar_color)
	};

};


#endif