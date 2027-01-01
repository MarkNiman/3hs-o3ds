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

#include <ui/menuselect.hh>
#include "panic.hh"

#define MIN(a,b) ((a)>(b)?(b):(a))


void ui::MenuSelect::setup()
{
	this->w = ui::screen_width(this->screen) - 10.0f;
	this->h = 20.0f;

	constexpr float y = 20.0f + (20.0f + 5.0f) * MAX_PER_PAGE;
	this->hint.setup(this->screen, str::hint_navigate);
	this->hint->set_x(5.0f);
	this->hint->set_y(y);
	this->hint->resize(0.4f, 0.4f);

	this->scrollbar.setup(this->screen, 0, 0);
	this->scrollbar.ptr()->set_y(20.0f);
}

void ui::MenuSelect::select(size_t pos, u32 pressed_keys)
{
	if(this->i < this->btns.size())
		this->btns[this->i]->set_border(false);
	this->i = pos;
	/* must be executed after this->i is set */
	if(this->cursor_move_callback)
		this->cursor_move_callback();
	if(this->i < this->btns.size())
		this->btns[this->i]->set_border(true);
	this->kdown = pressed_keys;
}

ui::Button *ui::MenuSelect::create_button()
{
	u32 myi = this->btns.size();
	bool should_scroll_before = this->should_scroll();
	ui::Button *b = ui::builder<ui::Button>(this->screen)
		.when_clicked([this, myi](ui::Button *) -> bool {
			/* pressing equates to clicking A */
			this->select(myi, KEY_A);
			this->call_current();
			return true;
		})
		.size(should_scroll_before ? this->w - 10.0f : this->w, this->h)
		.x(should_scroll_before ? 5.0f : ui::layout::center_x)
		.finalize();
	if(myi == 0) b->set_border(true);
	if((myi % MAX_PER_PAGE) == 0) b->set_y(20.0f);
	else                          b->set_y(ui::under(this->btns.back(), b, 5.0f));
	this->btns.push_back(b);
	if (!should_scroll_before && should_scroll()) {
		for (ui::Button *btn : this->btns) {
			btn->resize(this->w - 10.0f, this->h);
			btn->set_x(5.0f);
		}
	}

	return b;
}

void ui::MenuSelect::add_row(const std::string& s, callback_t c)
{
	panic_assert(!this->main_callback, "attempt to add callback row with main callback enabled");
	this->funcs.push_back(c);
	this->push_button(s);
}

void ui::MenuSelect::add_row(const std::string& label)
{
	panic_assert(this->main_callback, "attempt to add callback-less row without main callback");
	this->push_button(label);
}

void ui::MenuSelect::add_row(str::type sid)
{
	panic_assert(this->main_callback, "attempt to add callback-less row without main callback");
	this->push_button(sid);
}

void ui::MenuSelect::add_row(str::type sid, callback_t c)
{
	panic_assert(!this->main_callback, "attempt to add callback row with main callback enabled");
	this->funcs.push_back(c);
	this->push_button(sid);
}

float ui::MenuSelect::height()
{
	size_t s = this->btns.size();
	if(s == 0) return 0.0f;
	return s * this->h + (s - 1) * 5.0f;
}

float ui::MenuSelect::width()
{
	return this->w;
}

bool ui::MenuSelect::render(ui::Keys& k)
{
	panic_assert(this->btns.size() != 0, "Empty menuselect");

	u32 effective = k.kDown | k.kHeld;

#define MOVE(with) do { this->btns[this->i]->set_border(false); with; if(this->cursor_move_callback) this->cursor_move_callback(); this->btns[this->i]->set_border(true); } while(0)

	if (this->button_timeout == 0) {
		if (effective & KEY_UP) {
			if (this->i > 0) MOVE(--this->i);
			else             MOVE(this->i = this->btns.size() - 1);
		}
		if (effective & KEY_DOWN) {
			if (this->i < this->btns.size() - 1) MOVE(++this->i);
			else                                 MOVE(this->i = 0);
		}
		if (effective & KEY_LEFT) {
			if (this->i >= MAX_PER_PAGE) MOVE(this->i -= MAX_PER_PAGE);
			else                         MOVE(this->i = 0);
		}
		if (effective & KEY_RIGHT) {
			if (this->i + MAX_PER_PAGE < this->btns.size()) MOVE(this->i += MAX_PER_PAGE);
			else if (this->i < this->btns.size())           MOVE(this->i = this->btns.size() - 1);
		}

		if (k.kHeld & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT))
			this->button_timeout = MenuSelect::ButtonTimeoutHeld; /* the timeout is a bit less if we want to hold */
	} else {
		--this->button_timeout;
	}
#undef MOVE
	if(k.kDown & this->kdownmask)
	{
		this->kdown = k.kDown;
		this->call_current();
	}

	/* aka u32 i = start_of_page */
	u32 start = this->i - (this->i % MAX_PER_PAGE);
	u32 end = MIN(start + MAX_PER_PAGE, this->btns.size());
	for(u32 i = start; i < end; ++i)
		this->btns[i]->render(k);
	this->hint->render(k);

	if (this->should_scroll()) {
		this->scrollbar->update(std::min(MAX_PER_PAGE, this->btns.size()), this->btns.size(), ui::screen_height() - 45.0f, start);
		this->scrollbar->render(k);
	}

	return true;
}

void ui::MenuSelect::i18n_auto_update_setup()
{
	this->i18n_update_cb = [this](lang::type nlang) -> void {
		for (ui::Button *btn : this->btns) {
			if (btn->i18n_update_setup())
				btn->i18n_update(nlang);
		}
	};
	this->does_i18n_update = true;
}

void ui::MenuSelect::clear()
{
	this->funcs.clear();
	this->btns.clear();
}

void ui::MenuSelect::call_current()
{
	ui::RenderQueue::global()->render_and_then((std::function<bool()>) [this]() -> bool {
		if(this->main_callback) return this->main_callback();
		else                    return this->funcs[this->i]();
	});
}

