#include <cstb.hh>
#define STB_IMAGE_IMPLEMENTATION
#include <3rd/stb_image.h>

unsigned char *cstbi_load_gif_from_memory(const unsigned char *buffer, int len, int *x, int *y, int *frames, int **delays)
{
	int comp;
	stbi__context s;
	stbi__start_mem(&s, buffer, len);
	return (unsigned char *)stbi__load_gif_main(&s, delays, x, y, frames, &comp, 4);
}

int cstbi_is_gif_from_memory(const unsigned char *buf, int len) {
	stbi__context s;
	stbi__start_mem(&s, buf, len);
	return stbi__gif_test(&s);
}