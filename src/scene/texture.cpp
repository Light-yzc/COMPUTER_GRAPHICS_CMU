
#include "texture.h"

#include <iostream>

namespace Textures {


Spectrum sample_nearest(HDR_Image const &image, Vec2 uv) {
	//clamp texture coordinates, convert to [0,w]x[0,h] pixel space:
	float x = image.w * std::clamp(uv.x, 0.0f, 1.0f);
	float y = image.h * std::clamp(uv.y, 0.0f, 1.0f);

	//the pixel with the nearest center is the pixel that contains (x,y):
	int32_t ix = int32_t(std::floor(x));
	int32_t iy = int32_t(std::floor(y));

	//texture coordinates of (1,1) map to (w,h), and need to be reduced:
	ix = std::min(ix, int32_t(image.w) - 1);
	iy = std::min(iy, int32_t(image.h) - 1);

	return image.at(ix, iy);
}

Spectrum sample_bilinear(HDR_Image const &image, Vec2 uv) {
	// A1T6: sample_bilinear
	//TODO: implement bilinear sampling strategy on texture 'image'
	float x = image.w * std::clamp(uv.x, 0.0f, 1.0f) - 0.5f;
	float y = image.h * std::clamp(uv.y, 0.0f, 1.0f) - 0.5f;

	// Find the four neighboring texel centers.
	int32_t ix = int32_t(std::floor(x));
	int32_t iy = int32_t(std::floor(y));
	int32_t ix_1 = ix + 1;
	int32_t iy_1 = iy + 1;
	// Compute weights before clamping the indices to the image edges.
	float scale_x = x - ix;
	float scale_y = y - iy;
	ix = std::clamp(ix, 0, int32_t(image.w) - 1);
	ix_1 = std::clamp(ix_1, 0, int32_t(image.w) - 1);
	iy = std::clamp(iy, 0, int32_t(image.h) - 1);
	iy_1 = std::clamp(iy_1, 0, int32_t(image.h) - 1);
	Spectrum botton = (1 - scale_x) * image.at(ix, iy) + scale_x *image.at(ix_1, iy);
	Spectrum top = (1 - scale_x) * image.at(ix, iy_1) + scale_x *image.at(ix_1, iy_1);
	Spectrum res = (1 - scale_y) * botton + scale_y * top;
	return res;
	// return sample_nearest(image, uv); //placeholder so image doesn't look blank
}


Spectrum sample_trilinear(HDR_Image const &base, std::vector< HDR_Image > const &levels, Vec2 uv, float lod) {
	// A1T6: sample_trilinear
	//TODO: implement trilinear sampling strategy on using mip-map 'levels'
	int max_level = int(levels.size());
	lod = std::clamp(lod, 0.0f, float(max_level));
	int l0 = int(std::floor(lod));
	int l1 = std::min(l0 + 1, max_level);
	float t = lod - l0;
	auto image_at_level = [&](int level) -> HDR_Image const& {
		if (level == 0) return base;
		return levels[level - 1];
	};
	Spectrum l0_binlinear = sample_bilinear(image_at_level(l0), uv);
	Spectrum l1_binlinear = sample_bilinear(image_at_level(l1), uv);
	Spectrum out = (1 - t) * l0_binlinear + t * l1_binlinear;
	return out;
	// return sample_nearest(base, uv); //placeholder so image doesn't look blank
}

/*
 * generate_mipmap- generate mipmap levels from a base image.
 *  base: the base image
 *  levels: pointer to vector of levels to fill (must not be null)
 *
 * generates a stack of levels [1,n] of sizes w_i, h_i, where:
 *   w_i = max(1, floor(w_{i-1})/2)
 *   h_i = max(1, floor(h_{i-1})/2)
 *  with:
 *   w_0 = base.w
 *   h_0 = base.h
 *  and n is the smalles n such that w_n = h_n = 1
 *
 * each level should be calculated by downsampling a blurred version
 * of the previous level to remove high-frequency detail.
 *
 */
void generate_mipmap(HDR_Image const &base, std::vector< HDR_Image > *levels_) {
	assert(levels_);
	auto &levels = *levels_;


	{ // allocate sublevels sufficient to scale base image all the way to 1x1:
		int32_t num_levels = static_cast<int32_t>(std::log2(std::max(base.w, base.h)));
		assert(num_levels >= 0);

		levels.clear();
		levels.reserve(num_levels);

		uint32_t width = base.w;
		uint32_t height = base.h;
		for (int32_t i = 0; i < num_levels; ++i) {
			assert(!(width == 1 && height == 1)); //would have stopped before this if num_levels was computed correctly

			width = std::max(1u, width / 2u);
			height = std::max(1u, height / 2u);

			levels.emplace_back(width, height);
		}
		assert(width == 1 && height == 1);
		assert(levels.size() == uint32_t(num_levels));
	}

	//now fill in the levels using a helper:
	//downsample:
	// fill in dst to represent the low-frequency component of src
	auto downsample = [](HDR_Image const &src, HDR_Image &dst) {
		//dst is half the size of src in each dimension:
		assert(std::max(1u, src.w / 2u) == dst.w);
		assert(std::max(1u, src.h / 2u) == dst.h);
		for(uint32_t x = 0;  x < dst.w; x++){
			for (uint32_t y = 0; y < dst.h; y++){
				uint32_t sx = 2 * x;
				uint32_t sy = 2 * y;
				dst.at(x, y) = (0.25 * (
					src.at(sx, sy) + src.at(sx + 1, sy) + src.at(sx,     sy + 1)
          + src.at(sx + 1, sy + 1)
				));
			}
		}
		// A1T6: generate
		//TODO: Write code to fill the levels of the mipmap hierarchy by downsampling

		//Be aware that the alignment of the samples in dst and src will be different depending on whether the image is even or odd.

	};

	std::cout << "Regenerating mipmap (" << levels.size() << " levels): [" << base.w << "x" << base.h << "]";
	std::cout.flush();
	for (uint32_t i = 0; i < levels.size(); ++i) {
		HDR_Image const &src = (i == 0 ? base : levels[i-1]);
		HDR_Image &dst = levels[i];
		std::cout << " -> [" << dst.w << "x" << dst.h << "]"; std::cout.flush();

		downsample(src, dst);
	}
	std::cout << std::endl;
	
}

Image::Image(Sampler sampler_, HDR_Image const &image_) {
	sampler = sampler_;
	image = image_.copy();
	update_mipmap();
}

Spectrum Image::evaluate(Vec2 uv, float lod) const {
	if (image.w == 0 && image.h == 0) return Spectrum();
	if (sampler == Sampler::nearest) {
		return sample_nearest(image, uv);
	} else if (sampler == Sampler::bilinear) {
		return sample_bilinear(image, uv);
	} else {
		return sample_trilinear(image, levels, uv, lod);
	}
}

void Image::update_mipmap() {
	if (sampler == Sampler::trilinear) {
		generate_mipmap(image, &levels);
	} else {
		levels.clear();
	}
}

GL::Tex2D Image::to_gl() const {
	return image.to_gl(1.0f);
}

void Image::make_valid() {
	update_mipmap();
}

Spectrum Constant::evaluate(Vec2 uv, float lod) const {
	return color * scale;
}

} // namespace Textures
bool operator!=(const Textures::Constant& a, const Textures::Constant& b) {
	return a.color != b.color || a.scale != b.scale;
}

bool operator!=(const Textures::Image& a, const Textures::Image& b) {
	return a.image != b.image;
}

bool operator!=(const Texture& a, const Texture& b) {
	if (a.texture.index() != b.texture.index()) return false;
	return std::visit(
		[&](const auto& data) { return data != std::get<std::decay_t<decltype(data)>>(b.texture); },
		a.texture);
}
