#ifndef nblib_objects_icon_hh
#define nblib_objects_icon_hh

#include <nblib/nblib/nb/raw_array.hh>
#include <string>

#include <nblib/nb.hh>

namespace nb
{
	struct NbRawIcon
	{
		RawArrayPtr icon;
		BlobPtr image_format;
	};

	class Icon
	{
	public:
		static constexpr const char *magic = "TICN";

		nb::StatusCode deserialize(u8 *header, u32 header_size, u8 *blob, u32 blob_size)
		{
			if (header_size < sizeof(NbRawIcon))
				return nb::StatusCode::INPUT_DATA_TOO_SHORT;

			NbRawIcon *ihdr = reinterpret_cast<NbRawIcon *>(header);

			char *strdata = reinterpret_cast<char *>(blob);

			if (nb::ldr(ihdr->image_format)) {
				this->image_format = std::string(&strdata[nb::ldr(ihdr->image_format)]);
			}

			if (nb::ldr(ihdr->icon)) {
				nb::StatusCode c = nb::raw_array::parse_primitive_inline<u8>(this->image_data, nb::ldr(ihdr->icon), blob, blob_size);
				if (c != nb::StatusCode::SUCCESS)
					return c;
			}

			return nb::StatusCode::SUCCESS;
		}

		Icon() {}

		Icon(const Icon &other) = delete;
		Icon& operator=(const Icon &other) = delete;

		Icon(Icon&& other)
		{
			this->image_format = std::move(other.image_format);
			this->image_data = std::move(other.image_data);
		}

		std::string image_format;
		std::vector<u8> image_data;

	};
};

#endif