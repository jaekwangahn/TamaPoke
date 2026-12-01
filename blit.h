#pragma once
#include <stdint.h>

// Une los pixeles contiguos del mismo color de una fila de sprite: un fillRect
// por tramo en vez de uno por pixel (el resultado en pantalla es identico).
// key(c) da la clave de color del pixel c, o -1 si es transparente;
// emit(c0, len, key) recibe cada tramo opaco.
template <class Key, class Emit>
inline void forRuns(int w, Key key, Emit emit) {
  int c = 0, k = w > 0 ? key(0) : -1;
  while (c < w) {
    int c0 = c, kn = k;
    while (++c < w && (kn = key(c)) == k) {}
    if (k >= 0) emit(c0, c - c0, k);
    k = kn;  // la clave que corto el tramo abre el siguiente: no se vuelve a leer
  }
}

// clave de un pixel indexado: -1 = transparente (0xFF); en silueta todos los
// pixeles opacos comparten clave (se pintan del mismo color de tinta)
inline int indexedKey(uint8_t idx, bool sil) { return idx == 0xFF ? -1 : (sil ? 0 : idx); }

// lo mismo para los mapas de caracteres: '.' es transparente y el resto, su caracter
// (sin signo: spriteColor() lo recibe de vuelta con (char)key)
inline int charKey(char ch, bool sil) { return ch == '.' ? -1 : (sil ? 0 : (unsigned char)ch); }

// Follow diagonal edges where two adjoining samples agree. Transparent
// pixels participate as a single key, so the result composites on any floor.
template <class Key, class Emit>
inline void drawIndexedRuns(int w, int h, int scale, bool smooth, Key key, Emit emit) {
  const auto sample = [&](int x, int y) { return x < 0 || y < 0 || x >= w || y >= h ? -1 : key(x, y); };
  for (int y = 0; y < h; ++y) {
    if (!smooth || scale < 2) {
      forRuns(w, [&](int x) { return key(x, y); },
              [&](int x, int n, int color) { emit(x * scale, y * scale, n * scale, scale, color); });
      continue;
    }
    for (int half = 0; half < 2; ++half) {
      const auto offset = [&](int x) { return (x / 2) * scale + (x % 2) * (scale / 2); };
      const int dy = half ? scale / 2 : 0;
      const int height = half ? scale - scale / 2 : scale / 2;
      forRuns(w * 2, [&](int subX) {
        const int x = subX / 2, center = key(x, y);
        const int above = sample(x, y - 1), below = sample(x, y + 1);
        const int left = sample(x - 1, y), right = sample(x + 1, y);
        if (above == below || left == right) return center;
        const int vertical = half ? below : above;
        const int horizontal = subX % 2 ? right : left;
        return vertical == horizontal ? vertical : center;
      }, [&](int x, int n, int color) {
        emit(offset(x), y * scale + dy, offset(x + n) - offset(x), height, color);
      });
    }
  }
}

// Interpolate RGB565 channels independently to avoid carries across channels.
inline uint16_t blendRgb565(uint16_t a, uint16_t b, unsigned weight) {
  const uint32_t rb = ((a & 0xF81F) * (32 - weight) + (b & 0xF81F) * weight) >> 5;
  const uint32_t g = ((a & 0x07E0) * (32 - weight) + (b & 0x07E0) * weight) >> 5;
  return (rb & 0xF81F) | (g & 0x07E0);
}
