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

#ifndef inc_ui_image_provider_batch_lazy_hh
#define inc_ui_image_provider_batch_lazy_hh

#include "ui/image.hh"
#include <sync.hh>
#include <ui/icongrid.hh>

#include <queue>

namespace ui
{
	template <typename Loader>
	class BatchLazyImageProvider
	{
	public:
		// an interface for Loader to notify the loading/unloading of icons
		class LoaderContext
		{
			friend class BatchLazyImageProvider;

		public:
			typename Loader::DataType& data_for(size_t id)
			{
				return this->grid->get_state().images[id].data();
			}

			bool loaded_for(size_t id, ui::Image *img)
			{
				panic_assert(img, "loaded image was null");

				if (should_die())
					return true;

				BatchLazyImageProvider& prov = this->grid->get_state().images[id];
				prov.img = img;
				prov.is_loaded = true;
				return false;
			}

			void unloaded_for(size_t id)
			{
				if (should_die())
					return;

				BatchLazyImageProvider& prov = this->grid->get_state().images[id];
				if (prov.is_loaded)
				{
					delete prov.img;
					prov.img = nullptr;
					prov.is_loaded = false;
				}
			}

			bool should_die()
			{
				return this->grid->get_icon_iface().should_die();
			}

		private:
			IconGrid<BatchLazyImageProvider<Loader>> *grid;

			void set_icon_grid(IconGrid<BatchLazyImageProvider<Loader>> *grid)
			{
				this->grid = grid;
			}
		};

	public:
		// an interface for the icongrid to request loading/unloading icons
		class GridInterface {
			friend class BatchLazyImageProvider;
			using Container = std::tuple<size_t, size_t>;

		public:
			enum Operation { op_kill = 0, op_load = 1, op_unload = 2 };

			GridInterface()
			{
				s32 prio = 0;
				svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
				this->workthread = threadCreate(&GridInterface::_entrypoint, this, 64 * 1024, prio + 1, -2, false);
				panic_assert(this->workthread, "failed to create thread");
			}

			void set_icon_grid(IconGrid<BatchLazyImageProvider<Loader>> *grid)
			{
				this->loader_ctx.set_icon_grid(grid);
			}

			void set_loading_image(ui::Image *img)
			{
				this->loadimg = img;
			}

			void queue_batch(Container cont, bool load)
			{
				ctr::LockedInScope l { this->queue_lock };
				this->op_queue.emplace(Batch{std::move(cont), load ? op_load : op_unload});
				this->op_event.signal();
			}

			void kill() {
				{
					ctr::LockedInScope l { this->queue_lock };
					this->flags |= flag_kill;
					this->op_queue.emplace(Batch{{}, Operation::op_kill});
					this->op_event.signal();
				}
				threadJoin(this->workthread, U64_MAX);
				threadFree(this->workthread);
			}

		private:

			static void _entrypoint(void *arg)
			{
				GridInterface *me = (GridInterface *) arg;
				bool exit = false;

				while(1)
				{
					if (exit)
						break;

					me->op_event.wait();

					while (1)
					{
						Batch batch;
						{
							ctr::LockedInScope l { me->queue_lock };

							if (me->op_queue.empty())
								break;

							batch = std::move(me->op_queue.front());
							me->op_queue.pop();
						}

						if (batch.op == op_kill) {
							exit = true;
							break;
						}

						bool cancelled;

						if (batch.op == op_load) {
							Loader::batch_load(batch.cont, me->loader_ctx, cancelled);
							me->loader_ctx.grid->get_state().complete_load(cancelled);
						} else {
							Loader::batch_unload(batch.cont, me->loader_ctx);
						}

					}
				}
			}

			bool should_die()
			{
				return this->flags & flag_kill;
			}

			enum flag {
				flag_processing         = 1,
				flag_kill               = 2,
			};

			ctr::Event op_event { ctr::Event::ResetType::Oneshot };
			ui::Image *loadimg;
			Thread workthread;

			struct Batch {
				Container cont;
				Operation op;
			};

			std::queue<Batch> op_queue;

			ctr::Lock queue_lock;
			LoaderContext loader_ctx;
			u8 flags = 0;
		};

	public:
		BatchLazyImageProvider(typename Loader::DataType data)
			: data_st(data) { }

		BatchLazyImageProvider(const BatchLazyImageProvider& other) = delete;
		BatchLazyImageProvider& operator=(const BatchLazyImageProvider& other) = delete;

		BatchLazyImageProvider(BatchLazyImageProvider&& other) {
			this->data_st = other.data_st;
			this->img = other.img;
			other.img = nullptr;
			this->is_loaded = other.is_loaded;
			other.is_loaded = false;
		}

		BatchLazyImageProvider& operator=(BatchLazyImageProvider&& other) {
			this->data_st = other.data_st;
			this->img = other.img;
			other.img = nullptr;
			this->is_loaded = other.is_loaded;
			other.is_loaded = false;
			return *this;
		}

		~BatchLazyImageProvider()
		{
			if (this->is_loaded && this->img) {
				delete this->img;
				this->img = nullptr;
			}
		}

		ui::Image *get_image(GridInterface& ctx)
		{
			return this->is_loaded ? this->img : ctx.loadimg;
		}

		bool loaded() const { return this->is_loaded; }

		typename Loader::DataType& data()
		{
			return this->data_st;
		}

		const typename Loader::DataType& data() const
		{
			return this->data_st;
		}

	private:
		typename Loader::DataType data_st;
		bool is_loaded = false;
		ui::Image *img = nullptr;

	};
};

#endif