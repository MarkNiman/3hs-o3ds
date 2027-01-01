#ifndef inc_cstb_hh
#define inc_cstb_hh

unsigned char *cstbi_load_gif_from_memory(const unsigned char *buffer, int len, int *x, int *y, int *frames, int **delays);
int cstbi_is_gif_from_memory(const unsigned char *buf, int len);

#endif