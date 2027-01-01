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

#ifndef inc_ui_icongrid_hh
#define inc_ui_icongrid_hh

#include <ui/image.hh>
#include <ui/scroll_bar.hh>
#include <ui/base.hh>

#include <algorithm>

namespace ui
{
	template <typename TImage>
	class IconGrid : public ui::BaseWidget
	{ UI_WIDGET("IconGrid")
	public:
		static constexpr size_t selection_disabled = (size_t) -1;
		static constexpr float auto_arranged_padding = 8.0f;
		static constexpr float row_padding = 6.0f;
		static constexpr float border_size = 1.0f;
		static constexpr size_t button_timeout = 11;
		static constexpr size_t button_timeout_held = 7;

		class GridState; // forward declaration

		using on_item_action_type = std::function<bool(IconGrid<TImage> *, size_t, u32)>;
		using on_selection_changed_type = std::function<void(IconGrid<TImage> *, size_t)>;
		using on_load_type = std::function<bool(IconGrid<TImage> *, size_t, size_t)>;

		UI_BUILDER_EXTENSIONS()
		{
			UI_USING_BUILDER()
		public:
			ReturnValue automatically_arranged()
			{
				this->instance().state.flags |= autosize_columns;
				this->instance().update_column_count_state();
				return this->return_value();
			}

			ReturnValue selection()
			{
				this->instance().state.selected = 0;
				return this->return_value();
			}

			ReturnValue column_count(u8 val)
			{
				this->instance().colcount = val;
				this->instance().update_column_count_state();
				return this->return_value();
			}

			ReturnValue load_rowcount(size_t val)
			{
				this->instance().load_rowcount = val;
				this->instance().state.next_row_start = 0;
				this->instance().state.next_row_end = val - 1;
				return this->return_value();
			}

			ReturnValue icon_dimensions(u8 w, u8 h)
			{
				this->instance().set_dimensions(w, h);
				return this->return_value();
			}

			ReturnValue icon_dimensions(u8 wh)
			{
				return this->icon_dimensions(wh, wh);
			}

			ReturnValue buttons(u32 k)
			{
				this->instance().keys |= k;
				return this->return_value();
			}

			ReturnValue num_icon_batch_rows(u32 n)
			{
				this->instance().load_batch_rowcount = n;
				return this->return_value();
			}

			ReturnValue row_keep_threshold(u32 n)
			{
				this->instance().load_rowkeep_threshold = n;
				return this->return_value();
			}

			ReturnValue on_selection_changed(on_selection_changed_type cb)
			{
				this->instance().on_selection_changed_ = cb;
				return this->return_value();
			}

			ReturnValue on_item_action(on_item_action_type cb)
			{
				this->instance().on_item_action_ = cb;
				return this->return_value();
			}

			ReturnValue on_load_more(on_load_type cb)
			{
				this->instance().on_load_more_ = cb;
				return this->return_value();
			}

			ReturnValue on_unload(on_load_type cb)
			{
				this->instance().on_unload_ = cb;
				return this->return_value();
			}
		};

		void setup() override
		{
			this->scrollbar.setup(this->screen, 0, 0);
			this->icon_iface.set_icon_grid(this);
		}

		bool render(ui::Keys& keys) override
		{
			if (this->state.selected != IconGrid::selection_disabled)
			{
				u32 effective = keys.kDown | keys.kHeld;

				if (this->cur_button_timeout == 0)
				{
					if (effective & KEY_DOWN)
					{
						this->cur_button_timeout = IconGrid::button_timeout;
						if (this->state.selected + this->colcount < this->state.images.size())
						{
							this->set_selection_rel(+this->colcount);
							size_t minin = (this->state.rowshift + this->rowscreencount - 1) * this->colcount;
							size_t maxin = minin + this->colcount;
							if(this->state.selected >= minin && this->state.selected < maxin)
								set_rowshift(+1);
						}
					}

					if (effective & KEY_UP)
					{
						this->cur_button_timeout = IconGrid::button_timeout;
						if (this->state.selected >= this->colcount)
						{
							this->set_selection_rel(-this->colcount);
							if(this->state.rowshift > 0)
							{
								size_t minin = (this->state.rowshift - 1) * this->colcount;
								size_t maxin = minin + this->colcount;
								if(this->state.selected >= minin && this->state.selected < maxin)
									set_rowshift(-1);
							}
						}
					}

					if (effective & KEY_RIGHT)
					{
						this->cur_button_timeout = IconGrid::button_timeout;
						if(this->state.selected + 1 < this->state.images.size())
						{
							this->set_selection_rel(+1);
							size_t nextrowfirst = (this->state.rowshift + this->rowscreencount - 1) * this->colcount;
							if(this->state.selected == nextrowfirst)
								set_rowshift(+1);
						}
					}

					if (effective & KEY_LEFT)
					{
						this->cur_button_timeout = IconGrid::button_timeout;
						if(this->state.selected > 0)
						{
							this->set_selection_rel(-1);
							size_t prevrowlast = this->state.rowshift * this->colcount - 1;
							if(this->state.selected == prevrowlast)
								set_rowshift(-1);
						}
					}

					if (keys.kHeld & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT))
						this->cur_button_timeout = IconGrid::button_timeout_held; /* the timeout is a bit less if we want to hold */
				}
				else
				{
					--this->cur_button_timeout;
				}
			}

			int rowcount = (this->state.images.size() + this->colcount - 1) / this->colcount;
			this->scrollbar.ptr()->update(this->rowscreencount, rowcount, this->available_height() - 5.0f, this->state.rowshift);
			this->scrollbar.ptr()->render(keys);

			u32 i = this->state.rowshift * this->colcount;
			u32 iters = i + this->rowscreencount * this->colcount;
			if(iters > this->state.images.size())
				iters = this->state.images.size();

			for (u32 row = 0, col = 0; i < iters; ++i, ++col)
			{
				if(col == this->colcount)
				{
					col = 0;
					++row;
				}

				ui::Image *img = this->state.images[i].get_image(this->icon_iface);
				float img_w = img->width(), img_h = img->height();

				/* base position in the grid, points to the top left corner of the position in the grid */
				float base_xpos = this->startx + (col * this->colwidth);
				float base_ypos = this->y + (row * this->rowheight);

				/* make sure the image dimensions are correct for this grid's icon size */
				panic_assert(img_w <= this->iconsw && img_h <= this->iconsh, "icon size out of bounds for dimensions");

				/* position of the border, depends on image size */
				float border_xpos = base_xpos + (((float)this->iconsw / 2) - (img_w / 2));
				float border_ypos = base_ypos + (((float)this->iconsh / 2) - (img_h / 2));

				/* draw the border if there is an actual image, or if there isn't, to be able to distinguish an icon without an image that is selected from other nonselected icons */
				if (this->state.images[i].loaded() || (!this->state.images[i].loaded() && i == this->state.selected))
					C2D_DrawRectSolid(border_xpos, border_ypos, this->z, img_w + 2 * IconGrid::border_size, img_h + 2 * IconGrid::border_size, i == this->state.selected ? 0xFF00FF00 : 0xFF000000);
				/* draw the icon */
				img->draw(IconGrid::border_size + border_xpos, IconGrid::border_size + border_ypos, this->z);
			}

			return this->state.selected != selection_disabled && (keys.kDown & this->keys)
				? this->on_item_action_(this, this->state.selected, keys.kDown) : true;
		}

		float height() override
		{
			/* not entirely correct... oh well, good enough */
			unsigned rows = this->state.images.size() / this->colcount;
			return rows * this->rowheight;
		}

		float width() override
		{
			return this->available_width();
		}

		void set_x(float val) override
		{
			this->x = ui::transform(this, val);
			this->update_column_count_state();
		}

		void set_y(float val) override
		{
			this->y = val;
			this->scrollbar.ptr()->set_y(val);
		}

		template <typename ... Args>
		size_t emplace_back(Args&&... args)
		{
			size_t ret = this->state.images.size();
			this->state.images.emplace_back(std::forward<Args>(args)...);
			return ret;
		}

		size_t column_count() { return this->colcount; }
		size_t size() { return this->state.images.size(); }

		typename TImage::GridInterface& get_icon_iface()
		{
			return this->icon_iface;
		}

		void sort(std::function<bool(const TImage&, const TImage &)> by)
		{
			// unload all icons
			this->on_unload_(this, 0, this->state.images.size());

			std::sort(this->state.images.begin(), this->state.images.end(), by);

			this->state.reset_selection(this->load_rowcount);

			this->state.flags &= ~(load_requested|load_finished);

			// reload the first batch
			this->maybe_load_more();
		}

		void maybe_load_more()
		{
			if (!(this->state.flags & load_finished)) {
				if (this->state.next_unload_row_start != -1 && this->state.next_unload_row_end != -1) {
					size_t unload_start_idx = this->state.next_unload_row_start * this->colcount;
					size_t unload_count = (this->state.next_unload_row_end - this->state.next_unload_row_start + 1) * this->colcount;

					if (unload_count > this->state.images.size() - unload_start_idx) {
						unload_count -= (unload_count - (this->state.images.size() - unload_start_idx));
					}

					this->on_unload_(this, unload_start_idx, unload_count); /* unload set to be unloaded */
				}

				/* what we want in the grid */
				auto req = std::tie(this->state.requested_row_start, this->state.requested_row_end);
				/* what is present in the grid */
				auto loaded = std::tie(this->state.loaded_row_start, this->state.loaded_row_end);
				/* from button input and rowshift, on request, next becomes req */
				auto next = std::tie(this->state.next_row_start, this->state.next_row_end);

				if ((!(this->state.flags & load_requested) && this->state.next_row_start != -1 && this->state.next_row_end != -1) ||
					((this->state.flags & load_requested) && (next != req && loaded != req))) {
					size_t new_load_start_idx = this->state.next_row_start * this->colcount;
					size_t new_load_count = (this->state.next_row_end - this->state.next_row_start + 1) * this->colcount;

					if (new_load_count > this->state.images.size() - new_load_start_idx) {
						new_load_count -= (new_load_count - (this->state.images.size() - new_load_start_idx));
					}

					req = next;

					this->state.flags |= load_requested;
					this->state.flags &= ~load_finished;

					this->on_load_more_(this, new_load_start_idx, new_load_count);
				}
			}
		}

		class GridState
		{
		public:
			std::vector<TImage> images;

			GridState() :
				selected(IconGrid::selection_disabled),
				flags(0),
				rowshift(0),
				next_row_start(-1), next_row_end(-1),
				requested_row_start(-1), requested_row_end(-1),
				next_unload_row_start(-1), next_unload_row_end(-1),
				loaded_row_end(-1), loaded_row_start(0)
		 	{}

			size_t selected; /* currently selected image */
			u8 flags;
			size_t rowshift;
			int next_row_start, next_row_end; /* only valid when !(flags & load_completed) */
			int next_unload_row_start, next_unload_row_end; /* only valid when !(flags & load_completed) */
			int requested_row_start, requested_row_end;
			int loaded_row_end, loaded_row_start;

			void reset_selection(int rowcount) {
				selected = 0;
				rowshift = 0;
				next_row_start = 0;
				next_row_end = rowcount - 1;
				next_unload_row_start = next_unload_row_end = -1;
				loaded_row_end = -1;
				loaded_row_start = 0;
			}

			void complete_load(bool cancelled)
			{
				if (!cancelled) {
					this->flags |= load_finished;

					// when loading is complete, only then is the loaded range updated
					// hence, if it is not complete, it will keep trying to reload this range

					this->loaded_row_start = this->requested_row_start;
					this->loaded_row_end = this->requested_row_end;
				}

				this->flags &= ~load_requested;
			}

			GridState(const GridState& other) = delete;
			GridState& operator=(const GridState& other) = delete;

			GridState(GridState&& other) = default;
			GridState& operator=(GridState&& other) = default;
		};

		GridState& get_state() {
			return this->state;
		}

		void kill_icon_iface() {
			return this->icon_iface.kill();
		}

	private:
		void set_selection_rel(int mod)
		{
			this->state.selected += mod;
			this->on_selection_changed_(this, this->state.selected); /* new item selected */
		}

		void set_rowshift(int delta)
		{
			this->state.rowshift += delta;

			int rowcount = (this->state.images.size() + this->colcount - 1) / this->colcount;
			int visible_start = this->state.rowshift;
			int visible_end = std::min((int)this->state.rowshift + this->rowscreencount - 1, rowcount - 1);

			this->scrollbar.ptr()->update(this->rowscreencount, rowcount, this->available_height() - 5.0f, visible_start);

			if (delta == +1 && visible_end == this->state.loaded_row_end + 1) {
				this->state.flags &= ~(load_requested|load_finished);
				/* scrolling down case */

				int new_start = std::max((this->state.loaded_row_end + 1) - this->rowscreencount, 0);
				int new_end = std::min(new_start + this->load_rowcount - 1, rowcount - 1);
				int new_count = new_end - new_start + 1;

				int unload_start = this->state.loaded_row_start;
				int unload_end = this->state.loaded_row_start + (new_start - this->state.loaded_row_start) - 1;
				int unload_count = unload_end - unload_start + 1;

				int load_start = this->state.loaded_row_end + 1;
				int load_end = load_start + (new_end - this->state.loaded_row_end) - 1;
				int load_count = load_end - load_start + 1;

				this->state.next_row_start = new_start;
				this->state.next_row_end = new_end;

				this->state.next_unload_row_start = unload_start;
				this->state.next_unload_row_end = unload_end;

			} else if (delta == -1 && state.loaded_row_start == visible_start + 1) {
				this->state.flags &= ~(load_requested|load_finished);
				/* scrolling up case */

				int new_end = std::min((this->state.loaded_row_start - 1) + this->rowscreencount, rowcount - 1);
				int new_start = std::max(0, new_end - this->load_rowcount - 1);
				int new_count = new_end - new_start + 1;

				int unload_end = this->state.loaded_row_end;
				int unload_start = this->state.loaded_row_end - (this->state.loaded_row_end - new_end) + 1;
				int unload_count = unload_end - unload_start + 1;

				int load_end = this->state.loaded_row_start - 1;
				int load_start = load_end - (this->state.loaded_row_start - new_start) + 1;
				int load_count = load_end - load_start + 1;

				this->state.next_row_end = new_end;
				this->state.next_row_start = new_start;

				this->state.next_unload_row_start = unload_start;
				this->state.next_unload_row_end = unload_end;
			}

			this->maybe_load_more();
		}

		float available_width()
		{
			return ui::screen_width(this->screen) - (2*this->x);
		}

		float available_height()
		{
			return ui::screen_height() - this->y;
		}

		void update_column_count_state()
		{
			/* We need to recalculate the amount of columns we can use */
			if(this->state.flags & autosize_columns)
			{
				this->colcount = this->available_width() / (float) (this->iconsw + 2 * IconGrid::border_size + IconGrid::auto_arranged_padding);
			}
			/* Now we need to calculate how large one column will be
			 * given the specified column count */
			this->colwidth = this->available_width() / this->colcount;
			/* Now we can calculate where we should start drawing
			 * given the specified column width */
			/* TODO: Fix custom column width */
			float borderpadding = (this->available_width() - this->colwidth * this->colcount) / 2.0f;
			this->startx = this->x + borderpadding;
		}

		void set_dimensions(u8 w, u8 h)
		{
			this->iconsw = w;
			this->iconsh = h;
			this->update_column_count_state();
			/* rowheight is only dependent on the image height */
			this->rowheight = this->iconsh + 2 * IconGrid::border_size + IconGrid::row_padding;
			this->rowscreencount = (this->available_height() / this->rowheight) + 1;
			if (this->load_rowkeep_threshold == 0)
				this->load_rowkeep_threshold = this->rowscreencount;
		}

		/* callback types */
		on_item_action_type on_item_action_ = [](IconGrid<TImage> *, size_t, u32) -> bool { return true; };
		on_selection_changed_type on_selection_changed_ = [](IconGrid<TImage> *, size_t) -> void { };
		on_load_type on_load_more_ = [](IconGrid<TImage> *, size_t image_startidx, size_t count) -> bool { return true; };
		on_load_type on_unload_ = [](IconGrid<TImage> *, size_t image_startidx, size_t count) -> bool { return true; };

		/* status flags */
		enum flag {
			autosize_columns = 1,
			load_requested   = 2,
			load_finished    = 4,
		};

		/* non-exportable/importable state */

		u8 colcount = 0;
		u8 rowscreencount = 0;
		u8 iconsw;
		u8 iconsh;

		float startx, colwidth, rowheight;
		int load_rowcount = 0;
		int load_rowkeep_threshold = 0;
		int cur_button_timeout = 0;

		typename TImage::GridInterface icon_iface;

		/* exportable/importable state */
		GridState state;

		ui::ScopedWidget<ui::ScrollBar> scrollbar;
		u32 keys = KEY_A;
	};
}

#endif
