// ccad.cpp  ----------------------------------------------------
//    C wrappers for the OCCT-based CCAD library.
//-----------------------------------------------------------------

#include "ccad.h"   // the c header - it defines Shape, etc.
#include "ccad.hpp" // the c++ header - it defines c++ functions

#include <cstring>
#include <stddef.h> // size_t
#include <string>

//------------------------------------------------------------------
// Wrappers are wrapped in an extern "C" block so that the
// generated symbols are unmangled and can be linked from C-abi
// -----------------------------------------------------------------
extern "C" {

//----------  Memory management ------------------------------------
void ccad_free(Shape s) {
	ccadcpp_free(s);
}

//----------  2-D primitives ---------------------------------------
Shape ccad_circle(double cx, double cy, double radius) {
	return ccadcpp_circle(cx, cy, radius);
}

Shape ccad_rectangle(double x1, double y1, double x2, double y2) {
	return ccadcpp_rectangle(x1, y1, x2, y2);
}

Shape ccad_triangle(double x1, double y1,
		     double x2, double y2,
		     double x3, double y3) {
	return ccadcpp_triangle(x1, y1, x2, y2, x3, y3);
}

Shape ccad_polygon(const double *pts, size_t npts) {
	return ccadcpp_polygon(pts, npts);
}

//----------  3-D primitives ---------------------------------------
Shape ccad_sphere(double cx, double cy, double cz, double radius) {
	return ccadcpp_sphere(cx, cy, cz, radius);
}

Shape ccad_box(double x1, double y1, double z1,
		double x2, double y2, double z2) {
	return ccadcpp_box(x1, y1, z1, x2, y2, z2);
}

//----------  Transformations --------------------------------------
Shape ccad_translate(Shape s, double dx, double dy, double dz) {
	return ccadcpp_translate(s, dx, dy, dz);
}

Shape ccad_rotate(Shape s,
		   double ax, double ay, double az,
		   double ux, double uy, double uz,
		   double angle) {
	return ccadcpp_rotate(s, ax, ay, az, ux, uy, uz, angle);
}

Shape ccad_transform(Shape s, const double mat[16]) {
	return ccadcpp_transform(s, mat);
}

Shape ccad_scale(Shape s, double sx, double sy, double sz) {
	return ccadcpp_scale(s, sx, sy, sz);
}

Shape ccad_mirror(Shape s,
		   double ax, double ay, double az,
		   double ux, double uy, double uz) {
	return ccadcpp_mirror(s, ax, ay, az, ux, uy, uz);
}

//----------  Sweep / Extrude / Revolve ----------------------------
Shape ccad_extrude(Shape shape2d, double ux, double uy, double uz) {
	return ccadcpp_extrude(shape2d, ux, uy, uz);
}

Shape ccad_sweep(Shape profile, Shape path) {
	return ccadcpp_sweep(profile, path);
}

Shape ccad_revolve(Shape s,
		    double ax, double ay, double az,
		    double ux, double uy, double uz,
		    double angle) {
	return ccadcpp_revolve(s, ax, ay, az, ux, uy, uz, angle);
}

//----------  Loft -------------------------------------------------
Shape ccad_loft(const Shape *shapes, size_t n,
		 int solid, int ruled) {
	// C callers pass 0/1 for booleans - cast to bool here.--
	return ccadcpp_loft(shapes, n, solid != 0, ruled != 0);
}

//----------  Boolean operations -----------------------------------
Shape ccad_union(Shape a, Shape b) {
	return ccadcpp_union(a, b);
}

Shape ccad_difference(Shape a, Shape b) {
	return ccadcpp_difference(a, b);
}

Shape ccad_intersection(Shape a, Shape b) {
	return ccadcpp_intersection(a, b);
}

//----------  Splines & Advanced -----------------------------------
Shape ccad_quadratic_spline_wire(const double *pts, size_t npts) {
	return ccadcpp_quadratic_spline_wire(pts, npts);
}

Shape ccad_face_from_wire(Shape wire) {
	return ccadcpp_face_from_wire(wire);
}

//----------  Analysis ---------------------------------------------
int ccad_bounding_sphere(Shape s,
			  double *x, double *y, double *z, double *r) {
	return ccadcpp_bounding_sphere(s, x, y, z, r);
}

double ccad_volume(Shape s) {
	return ccadcpp_volume(s);
}

double ccad_surface_area(Shape s) {
	return ccadcpp_surface_area(s);
}

int ccad_centroid(Shape s,
		   double *cx, double *cy, double *cz) {
	return ccadcpp_centroid(s, cx, cy, cz);
}

int ccad_inertia(Shape s, double density,
		  double *Ixx, double *Iyy, double *Izz) {
	return ccadcpp_inertia(s, density, Ixx, Iyy, Izz);
}

int ccad_shape_type(Shape s) {
	return ccadcpp_shape_type(s);
}

//----------  Simplify ----------------------------------------------
Shape ccad_simplify(const Shape s) {
	return ccadcpp_simplify(s);
}

Shape ccad_simplify_to_solid(const Shape s) {
	return ccadcpp_simplify_to_solid(s);
}

Shape ccad_heal(Shape s) {
	return ccadcpp_heal(s);
}

int ccad_is_valid(Shape s) {
	return ccadcpp_is_valid(s);
}


//----------  I/O ---------------------------------------------------
static inline std::string make_string(const char *s, int len) {
	if(len < 0) { // negative -> use C-string length
		len = static_cast<int>(std::strlen(s));
	}
	return std::string(s, len);
}

/// Write:

int ccad_write_step(Shape s, const char *filename, int nlen) {
	std::string fname = make_string(filename, nlen);
	return ccadcpp_write_step(s, fname.c_str());
}

int ccad_write_stl(Shape s, const char *filename, int nlen, float resolution) {
	std::string fname = make_string(filename, nlen);
	return ccadcpp_write_stl(s, fname.c_str(), resolution);
}

// Buffer-based STL export (for WASM)
int ccad_stl_buffer_size(Shape s, float resolution) {
	return ccadcpp_stl_buffer_size(s, resolution);
}

int ccad_write_stl_to_buffer(Shape s, char *buffer, int buffer_size, float resolution) {
	return ccadcpp_write_stl_to_buffer(s, buffer, buffer_size, resolution);
}

int ccad_write_iges(Shape s, const char *filename, int nlen) {
	std::string fname = make_string(filename, nlen);
	return ccadcpp_write_iges(s, fname.c_str());
}

int ccad_write_obj(Shape s, const char *filename, int nlen, float resolution) {
	std::string fname = make_string(filename, nlen);
	return ccadcpp_write_obj(s, fname.c_str(), resolution);
}

/// Read:

Shape ccad_read_step(const char *filename, int nlen) {
	std::string fname = make_string(filename, nlen);
	return ccadcpp_read_step(fname.c_str());
}

Shape ccad_read_stl(const char *filename, int nlen) {
	std::string fname = make_string(filename, nlen);
	return ccadcpp_read_stl(fname.c_str());
}

Shape ccad_read_iges(const char *filename, int nlen) {
	std::string fname = make_string(filename, nlen);
	return ccadcpp_read_iges(fname.c_str());
}

Shape ccad_read_obj(const char *filename, int nlen) {
	std::string fname = make_string(filename, nlen);
	return ccadcpp_read_obj(fname.c_str());
}


//----------  Section / Offset / Shell ------------------------------
Shape ccad_section(Shape s, double px, double py, double pz,
		    double nx, double ny, double nz) {
	return ccadcpp_section(s, px, py, pz, nx, ny, nz);
}

Shape ccad_offset(Shape s, double distance) {
	return ccadcpp_offset(s, distance);
}

Shape ccad_shell(Shape s, double thickness) {
	return ccadcpp_shell(s, thickness);
}

//----------  Topology traversal -----------------------------------
int ccad_num_faces(Shape s) { return ccadcpp_num_faces(s); }
Shape ccad_get_face(Shape s, int index) { return ccadcpp_get_face(s, index); }
int ccad_num_edges(Shape s) { return ccadcpp_num_edges(s); }
Shape ccad_get_edge(Shape s, int index) { return ccadcpp_get_edge(s, index); }
int ccad_num_vertices(Shape s) { return ccadcpp_num_vertices(s); }
int ccad_get_vertex(Shape s, int index, double *x, double *y, double *z) {
	return ccadcpp_get_vertex(s, index, x, y, z);
}

//----------  Discretization ---------------------------------------
int ccad_edge_points(Shape edge, int npts, double *out_xyz) {
	return ccadcpp_edge_points(edge, npts, out_xyz);
}

int ccad_face_points(Shape face, int nu, int nv, double *out_xyz) {
	return ccadcpp_face_points(face, nu, nv, out_xyz);
}

//----------  Point / Normal / Ray queries -------------------------
int ccad_closest_point(Shape s, double px, double py, double pz,
			double *ox, double *oy, double *oz, double *dist) {
	return ccadcpp_closest_point(s, px, py, pz, ox, oy, oz, dist);
}

int ccad_ray_cast(Shape s, double ox, double oy, double oz,
		   double dx, double dy, double dz,
		   double *hx, double *hy, double *hz, double *dist) {
	return ccadcpp_ray_cast(s, ox, oy, oz, dx, dy, dz, hx, hy, hz, dist);
}

int ccad_surface_normal(Shape face, double u, double v,
			 double *nx, double *ny, double *nz) {
	return ccadcpp_surface_normal(face, u, v, nx, ny, nz);
}

//----------  Triangle extraction ----------------------------------
int ccad_get_triangles(Shape s, float resolution,
			float *verts, int *indices,
			int max_tris, int *out_nverts, int *out_ntris) {
	return ccadcpp_get_triangles(s, resolution, verts, indices,
	                             max_tris, out_nverts, out_ntris);
}

//----------  Spline (generalized) ---------------------------------
Shape ccad_spline_wire(const double *pts, size_t npts, int order) {
	return ccadcpp_spline_wire(pts, npts, order);
}

//----------  Compound / Explode -----------------------------------
Shape ccad_compound(const Shape *shapes, size_t n) {
	return ccadcpp_compound(shapes, n);
}

int ccad_explode(Shape compound, Shape *out, size_t max_out) {
	return ccadcpp_explode(compound, out, max_out);
}

//----------  Implicit function evaluation -------------------------
Shape ccad_eval_implicit(ccad_implicit_fn fn, void *user_data,
			  double x_min, double y_min, double z_min,
			  double x_max, double y_max, double z_max,
			  double cell_size) {
	return ccadcpp_eval_implicit(fn, user_data,
		x_min, y_min, z_min, x_max, y_max, z_max, cell_size);
}

Shape ccad_mesh_clean(Shape s, double min_volume_fraction) {
	return ccadcpp_mesh_clean(s, min_volume_fraction);
}

} //extern "C"--
