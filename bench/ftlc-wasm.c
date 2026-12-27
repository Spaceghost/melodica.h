/* FTLC wasm32 uses 64-bit size_t. Only Melodica's lengths and offsets
 * follow the 32-bit protocol layout. Keep the C library declarations intact. */
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#define size_t uint32_t
#include "../bindings/melodica.c"
#undef size_t

typedef char check_layout[sizeof(melodica_slice) == 8 &&
                          sizeof(melodica_track_view) == 80 &&
                          sizeof(melodica_station_view) == 44 &&
                          sizeof(melodica_login_view) == 36 ? 1 : -1];
