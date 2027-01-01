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

#ifndef inc_ui_image_provider_static_hh
#define inc_ui_image_provider_static_hh

#include <ui/icongrid.hh>

namespace ui
{
	class ImageProvider
	{
	public:
		class LoadContext {
		public:
			void set_icon_grid(IconGrid<ImageProvider> *) { }
			/* no data required */
		};
	public:
		ImageProvider(const C2D_Image& imgb) : img(imgb) {}
		C2D_Image get_image(LoadContext&) { return this->img; }

	private:
		C2D_Image img;

	};
};

#endif