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

#ifndef inc_ui_image_provider_lazy_hh
#define inc_ui_image_provider_lazy_hh

#include <sync.hh>
#include <ui/icongrid.hh>

namespace ui
{
	template <typename Loader>
	class LazyImageProvider
	{
	public:
		class LoadContext {
			friend class LazyImageProvider;

		public:
			LoadContext() :
				signal_complete(ctr::Event::ResetType::Oneshot),
				signal_work(ctr::Event::ResetType::Oneshot)
			{
				s32 prio = 0;
				svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
				this->workthread = threadCreate(&LoadContext::_entrypoint, this, 64 * 1024, prio + 1, -2, false);
				panic_assert(this->workthread, "faild to create thread");
			}

			~LoadContext()
			{
				if(this->current_load)
					this->signal_complete.wait();
				this->signal_work.signal();
				threadJoin(this->workthread, U64_MAX);
				threadFree(this->workthread);
			}

			void set_icon_grid(IconGrid<LazyImageProvider<Loader>> *) { }

			void set_loading_image(C2D_Image img)
			{
				this->loadimg = img;
			}

		private:
			LazyImageProvider *current_load = nullptr;
			C2D_Image loadimg;
			Thread workthread;

			ctr::Event signal_complete;
			ctr::Event signal_work;
			ctr::Lock lock;

			static void _entrypoint(void *arg)
			{
				LoadContext *me = (LoadContext *) arg;

				while(1)
				{
					me->signal_work.wait();
					/* We're done with this thread; we can exit now */
					if(!me->current_load) break;
					me->current_load->perform_load();
					me->current_load = nullptr;
					me->signal_complete.signal();
				}
			}

			bool is_available_for_work()
			{
				return !current_load;
			}

			bool is_loading(LazyImageProvider *me)
			{
				return this->current_load == me;
			}

			void enqueue_image_load(LazyImageProvider *me)
			{
				this->current_load = me;
				this->signal_work.signal();
			}

		};

	public:
		LazyImageProvider(typename Loader::DataTypeRef data)
			: data_st(data) { }

		~LazyImageProvider()
		{
			if(this->has_image_loaded())
				Loader::unload(this->img);
		}

		C2D_Image get_image(LoadContext& ctx)
		{
			if(ctx.is_loading(this))
				return ctx.loadimg;

			if(!this->has_image_loaded())
			{
				if(ctx.is_available_for_work())
					ctx.enqueue_image_load(this);
				return ctx.loadimg;
			}

			return this->img;
		}

		typename Loader::DataTypeRef data()
		{
			return this->data_st;
		}

	private:
		C2D_Image img = {nullptr, nullptr};
		typename Loader::DataType data_st;

		bool has_image_loaded()
		{
			return !!this->img.tex;
		}

		void perform_load()
		{
			Loader::load(this->data(), &this->img);
			panic_assert(this->img.tex, "failed to load image");
		}

	};
};

#endif