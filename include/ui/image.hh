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

#ifndef inc_ui_image_hh
#define inc_ui_image_hh

#include "image_ldr.hh"
#include "ui/base.hh"
#include <vector>

#include <3rd/stb_image.h>
#include <cstb.hh>

namespace ui
{
	class BasicImage;
	class GifImage;
	class ThemeImage;

	class Image
	{
	public:
		virtual ~Image() = default;
		virtual float height() = 0;
		virtual float width() = 0;

		virtual void draw(float x, float y, float z) = 0;
	};

	class ThemeImage : public Image
	{
	public:
		ThemeImage(u32 image_id) : image_id(image_id) { }

		float height() override { return this->get_image()->subtex->height; }
		float width() override { return this->get_image()->subtex->width; }

		void draw(float x, float y, float z) override {
			C2D_DrawImageAt(*this->get_image(), x, y, z);
		}

	private:
		const C2D_Image *get_image() {
			return settings::current_theme()->get_image(this->image_id);
		}

		u32 image_id;
	};

	class BasicImage : public Image
	{
	public:
		float height() override { return image.subtex->height; }
		float width() override { return image.subtex->width; }

		~BasicImage() override {
			if (this->allocated_image)
				delete_image(image);
		}

		void load(C2D_Image img) { this->image = img; }
		bool load(const u8 *buf, size_t size) {
			int width, height;

			u8 *imagedata = stbi_load_from_memory(buf, size, &width, &height, NULL, 4);
			if (!imagedata)
				return false;

			rgba_to_abgr((u32 *)imagedata, width, height);
			load_abgr8(&this->image, (u32 *)imagedata, width, height);
			free(imagedata);

			this->allocated_image = true;
			return true;
		}
		void load(ui::sprite id) {
			this->image = ui::SpriteStore::get_by_id(id).image;
		}

		void draw(float x, float y, float z) override {
			C2D_DrawImageAt(this->image, x, y, z);
		}

	private:
		C2D_Image image;
		bool allocated_image = false;
	};

	static u32 next_pow2(u32 i)
	{
		--i;
		i |= i >> 1;
		i |= i >> 2;
		i |= i >> 4;
		i |= i >> 8;
		i |= i >> 16;
		++i;

		return i;
	}

	static u32 load_abgr8_horiz(C2D_Image *image, u32 *data, u16 framew, u16 frameh, u16 nframes)
	{
		Tex3DS_SubTexture *subtex = new Tex3DS_SubTexture;
		C3D_Tex *tex = new C3D_Tex;

		u32 totalw = nframes * framew;
		u32 cur_texw = std::min<u32>(next_pow2(totalw), 1024);

		u32 img_per_row = cur_texw / framew;
		u32 nrows = (nframes + img_per_row - 1) / img_per_row;

		u32 texw = cur_texw;
		u32 texh = next_pow2(nrows * frameh);

		panic_assert(texh <= 512, "grid does not fit in one texture");

		subtex->width = framew;
		subtex->height = frameh;

		/* subtex coordinates to be selected later */

		panic_assert(C3D_TexInit(tex, texw, texh, GPU_RGBA8), "failed to load C3D texture");
		u32 *dst = (u32 *) tex->data;

		memset(dst, 0x00, texh * texw * 4);
		u32 dst_pos;

		for (u32 i = 0; i < nframes; i++)
		{
			u32 row = i / img_per_row;
			u32 col = i % img_per_row;

			for (u16 x = col * framew; x < (col * framew) + framew; x++)
			{
				for (u16 y = row * frameh; y < (row * frameh) + frameh; y++)
				{
					dst_pos = ((((y >> 3) * (texw >> 3) + (x >> 3)) << 6) + ((x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3)));
					memcpy(&dst[dst_pos], &data[(y - (row * frameh)) * framew + x - (col * framew)], 4);
				}
			}

			data += framew * frameh;
		}


		C3D_TexFlush(tex);

		image->subtex = subtex;
		image->tex = tex;

		return img_per_row;
	}

	class GifImage : public Image
	{
	public:
		static constexpr const float frame_rate = 60.0f;
		static constexpr const float frame_time_ms = 1000.0f / frame_rate;

		float height() override { return frameheight; }
		float width() override { return framewidth; }

		~GifImage() override {
			delete_image(this->framestrip);
		}

		bool load(const u8 *data, size_t size) {
			int width, height, nframes;
			int *delays = nullptr;

			u8 *framedata = cstbi_load_gif_from_memory(data, size, &width, &height, &nframes, &delays);

			if (!framedata)
				return false;

			rgba_to_abgr((u32 *)framedata, width * nframes, height);
			this->frames_per_row = load_abgr8_horiz(&this->framestrip, (u32 *)framedata, width, height, nframes);

			this->framewidth = width;
			this->frameheight = height;

			for (int i = 0; i < nframes; i++) {
				this->frame_delays.push_back(std::max<int>(std::round((float)(delays[i]) / frame_time_ms), 1));
			}

			this->select_frame(0);

			free(framedata);
			free(delays);
			return true;
		}

		void draw(float x, float y, float z) override {
			C2D_DrawImageAt(this->framestrip, x, y, z);

			if (this->cur_frame_remaining_frames--) {
				return;
			} else {
				if (++this->cur_frame_idx >= this->frame_delays.size())
					this->cur_frame_idx = 0;

				select_frame(this->cur_frame_idx);
			}
		}
	private:
		float frameheight, framewidth;
		int cur_frame_idx = 0;
		int cur_frame_remaining_frames = 0;

		void select_frame(int i) {
			Tex3DS_SubTexture *subtex = const_cast<Tex3DS_SubTexture *>(this->framestrip.subtex);

			u32 row = i / this->frames_per_row;
			u32 col = i % this->frames_per_row;

			subtex->left = ((float)col * this->framewidth) / (float)this->framestrip.tex->width;
			subtex->right = ((float)(col + 1) * this->framewidth) / (float)this->framestrip.tex->width;

			subtex->top = 1.0f - (((float)row * this->frameheight) / (float)this->framestrip.tex->height);
			subtex->bottom = 1.0f - (((float)(row + 1) * this->frameheight) / (float)this->framestrip.tex->height);

			this->cur_frame_remaining_frames = this->frame_delays[i];
		}

		C2D_Image framestrip;
		u32 frames_per_row;
		std::vector<int> frame_delays;
	};

	class ImageWidget : public BaseWidget
	{ UI_WIDGET("ImageWidget")
	public:
		float width() override { return this->img->width(); }
		float height() override { return this->img->height(); }

		void setup(ui::Image *img) { this->img = img; }

		bool render(ui::Keys& keys) override {
			this->img->draw(this->x, this->y, this->z);
			return true;
		}
	private:
		ui::Image *img;
	};

	static ui::Image *load_image(const u8 *buf, size_t size) {
		if (cstbi_is_gif_from_memory(buf, size)) {
			ui::GifImage *gif = new ui::GifImage;
			if (!gif->load(buf, size)) {
				delete gif;
				return nullptr;
			}

			return gif;
		}

		ui::BasicImage *img = new ui::BasicImage;
		if (!img->load(buf, size)) {
			delete img;
			return nullptr;
		}
		return img;
	}
};

#endif