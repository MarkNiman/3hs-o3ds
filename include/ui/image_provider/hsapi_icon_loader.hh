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

#ifndef iinc_ui_image_provider_hsapi_icon_hh
#define iinc_ui_image_provider_hsapi_icon_hh

#include <ui/image_provider/batch_lazy.hh>
#include <ui/base.hh>
#include <ui/image.hh>

#include <hsapi.hh>

namespace ui
{
	struct hsapi_icon_loader
	{
		using DataType = const hsapi::PartialTitle *;

		using Provider = ui::BatchLazyImageProvider<hsapi_icon_loader>;

		static void batch_unload(std::tuple<size_t, size_t> batch, Provider::LoaderContext& loader_ctx)
		{
			auto [ start_id, count ] = batch;
			for (size_t i = start_id; i < start_id + count; i++)
			{
				if (loader_ctx.should_die())
					break;

				loader_ctx.unloaded_for(i);
			}
		}

		static Result batch_load(std::tuple<size_t, size_t> batch, Provider::LoaderContext& loader_ctx, bool& cancelled)
		{
			auto [start_id, count] = batch;
			C2D_Image img;
			int x, y;
			cancelled = false;

			std::vector<hsapi::hid> id_titles(count);
			for (size_t i = start_id; i < start_id + count; i++)
				id_titles[i - start_id] = loader_ctx.data_for(i)->id;

			std::vector<hsapi::TitleIcon> icons;

			Result res = hsapi::scall(hsapi::get_icon_batch, icons, id_titles);
			if (R_FAILED(res)) return res;

			size_t icon_idx = 0;
			u32 num_processed = 0;

			for (size_t i = start_id; i < start_id + count; i++, ++num_processed)
			{
				if (loader_ctx.should_die()) {
					cancelled = true;
					break;
				}

				const hsapi::TitleIcon& icon = icons[icon_idx++];

				if (!icon.image_data.size())
					continue; /* no icon */

				ui::Image *img = ui::load_image(icon.image_data.data(), icon.image_data.size());
				if (!img) {
					continue;
				}
				cancelled |= loader_ctx.loaded_for(i, img);
			}

			return 0;
		}
	};
}

#endif