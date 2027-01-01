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

#include <hsapi.hh>
#include <image_ldr.hh>

#include "stb_image.h"

void theme_preview(hsapi::hid id)
{
	std::string png_data;
	if(R_FAILED(hsapi::call(hsapi::get_theme_preview_png, png_data, (hsapi::hid) id)))
		return;
	int x, y;
	u8 *bitmap = stbi_load_from_memory((const u8 *) png_data.data(), png_data.size(), &x, &y, NULL, 4);
	/* invalid file */
	if(!bitmap || x < ui::dimensions::width_top || y != ui::dimensions::height * 2)
	{
		ui::notice(str::invalid_theme_preview);
		return;
	}
	u32 bottom_offset = 4 * x * (y / 2);

	rgba_to_abgr((u32 *) bitmap, x, y);

	C2D_Image bottom, top;
	load_abgr8(&top, (u32 *) bitmap, x, ui::dimensions::height);
	load_abgr8(&bottom, (u32 *) (bitmap + bottom_offset), x, ui::dimensions::height);

	ui::I18NEnabledRenderQueue queue;
	ui::builder<ui::Sprite>(ui::Screen::top, ui::Sprite::image, (u32) &top)
		.x(ui::layout::center_x)
		.y(ui::layout::center_y)
		.add_to(queue);
	ui::builder<ui::Sprite>(ui::Screen::bottom, ui::Sprite::image, (u32) &bottom)
		.x(ui::layout::center_x)
		.y(ui::layout::center_y)
		.add_to(queue);

	ui::Keys keys = ui::RenderQueue::get_keys();
	while(queue.render_exclusive_frame(keys) && !keys.kDown)
		keys = ui::RenderQueue::get_keys();

	delete_image(bottom);
	delete_image(top);
	free(bitmap);
}