// Single translation unit holding the stb_image implementation. PNG included: a modded build stores some
// textures as plain PNGs under their bare names, next to the containers.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#include <stb_image.h>
