
#include "camera.h"
#include "../gui/manager.h"
#include "../pathtracer/samplers.h"
#include "../test.h"

std::pair<Ray, float> Camera::sample_ray(RNG &rng, uint32_t px, uint32_t py) {
	//A3T1 - step 1 - camera rays

	//Sample a ray that starts at the origin and passes through pixel (px,py) + random offset on the sensor plane.
	//
	//Because cameras look down the -z axis, the "sensor plane" is
	// the rectangle from (-w/2,-h/2,-1) to (w/2,h/2,-1)
	// where:
	//  h is such that the angle made by (0,-h/2,-1) - (0,0,0) - (0,h/2,-1) is `vertical_fov`
	//  and w / h is given by `aspect_ratio`.
	//
	//The relationship between sensor pixels and the sensor plane is such that
	//  sensor pixel location (0,0) maps to (-w/2,-h/2,-1),
	//  and sensor pixel location (film.width,film.height) maps to (w/2,h/2,-1).

	//Compute the position on the sensor (in pixels):
	Samplers::Rect s;
	Vec2 offset = s.sample(rng);
	float offset_pdf = s.pdf(offset);
	Vec2 sensor_pixel = Vec2(float(px), float(py)) + offset;

	//TODO: Transform from sensor pixels into world position on the sensor plane
	(void)sensor_pixel;
	float h = 2 * std::tan(Radians(vertical_fov / 2)) * 1;
	float w = h * aspect_ratio;
	float u = sensor_pixel.x / film.width;
	float v = sensor_pixel.y / film.height;
	float x = (u - 0.5) * w;
	float y = (v - 0.5) * h;
	Vec3 res;
	res.x = x * focal_dist;
	res.y = y * focal_dist;
	res.z = -1;
	Vec3 canemra = Vec3((rng.unit() - 0.5f) * aperture_size, (rng.unit() - 0.5f) * aperture_size, 0.0);
	//Build ray:
	Ray ray;
	ray.point = Vec3(); //ray should start at the origin
	ray.dir = canemra.unit() - res.unit(); //TODO: compute from sensor plane position
	ray.depth = film.max_ray_depth; //rays should, by default, go as deep as the max depth parameter allows
	
   	return {ray, offset_pdf};
}


Mat4 Camera::projection() const {
	return Mat4::perspective(vertical_fov, aspect_ratio, near_plane);
}

GL::Lines Camera::to_gl() const {

	GL::Lines cage;

	// float ap = near_plane * std::tan(Radians(vertical_fov) / 2.0f);
	float h = 2.0f * std::tan(Radians(vertical_fov) / 2.0f);
	float w = aspect_ratio * h;

	Vec3 tr = Vec3(0.5f * w, 0.5f * h, -1.0f) * focal_dist;
	Vec3 tl = Vec3(-0.5f * w, 0.5f * h, -1.0f) * focal_dist;
	Vec3 br = Vec3(0.5f * w, -0.5f * h, -1.0f) * focal_dist;
	Vec3 bl = Vec3(-0.5f * w, -0.5f * h, -1.0f) * focal_dist;

	Vec3 ftr = Vec3(0.5f * aperture_size, 0.5f * aperture_size, -near_plane);
	Vec3 ftl = Vec3(-0.5f * aperture_size, 0.5f * aperture_size, -near_plane);
	Vec3 fbr = Vec3(0.5f * aperture_size, -0.5f * aperture_size, -near_plane);
	Vec3 fbl = Vec3(-0.5f * aperture_size, -0.5f * aperture_size, -near_plane);

	cage.add(ftl, ftr, Gui::Color::black);
	cage.add(ftr, fbr, Gui::Color::black);
	cage.add(fbr, fbl, Gui::Color::black);
	cage.add(fbl, ftl, Gui::Color::black);

	cage.add(ftr, tr, Gui::Color::black);
	cage.add(ftl, tl, Gui::Color::black);
	cage.add(fbr, br, Gui::Color::black);
	cage.add(fbl, bl, Gui::Color::black);

	cage.add(bl, tl, Gui::Color::black);
	cage.add(tl, tr, Gui::Color::black);
	cage.add(tr, br, Gui::Color::black);
	cage.add(br, bl, Gui::Color::black);

	return cage;
}

bool operator!=(const Camera& a, const Camera& b) {
	return a.vertical_fov != b.vertical_fov || a.aspect_ratio != b.aspect_ratio || a.near_plane != b.near_plane
		   || a.aperture_shape != b.aperture_shape || a.aperture_size != b.aperture_size || a.focal_dist != b.focal_dist
	       || a.film.width != b.film.width || a.film.height != b.film.height
	       || a.film.samples != b.film.samples || a.film.max_ray_depth != b.film.max_ray_depth
	       || a.film.sample_pattern != b.film.sample_pattern
	;
}
