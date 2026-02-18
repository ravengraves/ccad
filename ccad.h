#ifndef CCAD_H
#define CCAD_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

/* Opaque handle e.g. for TopoDS_Shape* */
typedef void *Shape;

/* ---- shape creation --------------------------------------------------- */
Shape ccad_circle(double cx, double cy, double radius);
Shape ccad_rectangle(double x1, double y1, double x2, double y2);
Shape ccad_triangle(double x1, double y1, double x2, double y2, double x3, double y3);
Shape ccad_polygon(const double *pts, size_t npts);

Shape ccad_sphere(double cx, double cy, double cz, double radius);
Shape ccad_box(double x1, double y1, double z1, double x2, double y2, double z2);

/* ---- transformations -------------------------------------------------- */
Shape ccad_translate(Shape s, double dx, double dy, double dz);
Shape ccad_rotate(Shape s, double ax, double ay, double az,
		   double ux, double uy, double uz, double angle);
Shape ccad_scale(Shape s, double sx, double sy, double sz);
Shape ccad_mirror(Shape s, double ax, double ay, double az,
		   double ux, double uy, double uz);
Shape ccad_transform(Shape s, const double mat[16]);

/* ---- boolean / set ops ------------------------------------------------- */
Shape ccad_union(Shape a, Shape b);
Shape ccad_difference(Shape a, Shape b);
Shape ccad_intersection(Shape a, Shape b);

/* ---- extrude / sweep / revolve / loft ---------------------------------- */
Shape ccad_extrude(Shape shape2d, double ux, double uy, double uz);
Shape ccad_sweep(Shape profile, Shape path);
Shape ccad_revolve(Shape s, double ax, double ay, double az,
		    double ux, double uy, double uz, double angle);
Shape ccad_loft(const Shape *shapes, size_t n, int solid, int ruled);

/* ---- advanced primitives ----------------------------------------------- */
Shape ccad_quadratic_spline_wire(const double *pts, size_t npts);
Shape ccad_spline_wire(const double *pts, size_t npts, int order);
Shape ccad_face_from_wire(Shape wire);

/* ---- geometry cleanup -------------------------------------------------- */
Shape ccad_simplify(const Shape s);
Shape ccad_simplify_to_solid(const Shape s);
Shape ccad_heal(Shape s);
int   ccad_is_valid(Shape s);

/* ---- section / offset / shell ------------------------------------------ */
Shape ccad_section(Shape s, double px, double py, double pz,
		    double nx, double ny, double nz);
Shape ccad_offset(Shape s, double distance);
Shape ccad_shell(Shape s, double thickness);

/* ---- topology traversal ------------------------------------------------ */
int   ccad_num_faces(Shape s);
Shape ccad_get_face(Shape s, int index);
int   ccad_num_edges(Shape s);
Shape ccad_get_edge(Shape s, int index);
int   ccad_num_vertices(Shape s);
int   ccad_get_vertex(Shape s, int index, double *x, double *y, double *z);

/* ---- discretization (sample points along edges/faces) ------------------ */
int ccad_edge_points(Shape edge, int npts, double *out_xyz);
int ccad_face_points(Shape face, int nu, int nv, double *out_xyz);

/* ---- point / normal / ray queries -------------------------------------- */
int ccad_closest_point(Shape s, double px, double py, double pz,
			double *ox, double *oy, double *oz, double *dist);
int ccad_ray_cast(Shape s, double ox, double oy, double oz,
		   double dx, double dy, double dz,
		   double *hx, double *hy, double *hz, double *dist);
int ccad_surface_normal(Shape face, double u, double v,
			 double *nx, double *ny, double *nz);

/* ---- triangle extraction ----------------------------------------------- */
int ccad_get_triangles(Shape s, float resolution,
			float *verts, int *indices,
			int max_tris, int *out_nverts, int *out_ntris);

/* ---- compound / explode ------------------------------------------------ */
Shape ccad_compound(const Shape *shapes, size_t n);
int   ccad_explode(Shape compound, Shape *out, size_t max_out);

/* ---- implicit function evaluation (marching cubes → B-Rep) ------------- */
/* User-supplied signed distance function: negative = inside, positive = outside */
typedef float (*ccad_implicit_fn)(double x, double y, double z, void *user_data);

Shape ccad_eval_implicit(ccad_implicit_fn fn, void *user_data,
			  double x_min, double y_min, double z_min,
			  double x_max, double y_max, double z_max,
			  double cell_size);

/* ---- mesh cleanup ------------------------------------------------------ */
/* Remove disconnected mesh components smaller than min_volume_fraction of total.
   Returns a new shape with only the large components. */
Shape ccad_mesh_clean(Shape s, double min_volume_fraction);

/* ---- analysis / diagnostics -------------------------------------------- */
int ccad_bounding_sphere(Shape s, double *x, double *y, double *z,
			  double *r);
double ccad_volume(Shape s);
double ccad_surface_area(Shape s);
int ccad_centroid(Shape s, double *cx, double *cy, double *cz);
int ccad_inertia(Shape s, double density,
		  double *Ixx, double *Iyy, double *Izz);

// 0 = Edge, 1 = Wire, 2 = Face, 3 = Solid, 4 = Other
int ccad_shape_type(Shape s);

/* ---- mesh / export ----------------------------------------------------- */
int ccad_write_step(Shape s, const char *filename, int nlen);
int ccad_write_stl(Shape s, const char *filename, int nlen, float resolution);
int ccad_write_iges(Shape s, const char *filename, int nlen);
int ccad_write_obj(Shape s, const char *filename, int nlen, float resolution);

// Buffer-based export (for WASM) - no string length needed for buffer operations
int ccad_stl_buffer_size(Shape s, float resolution);
int ccad_write_stl_to_buffer(Shape s, char *buffer, int buffer_size, float resolution);

Shape ccad_read_step(const char *filename, int nlen);
Shape ccad_read_stl(const char *filename, int nlen);
Shape ccad_read_iges(const char *filename, int nlen);
Shape ccad_read_obj(const char *filename, int nlen);

/* ---- Memory management ------------------------------------------------- */
void ccad_free(Shape s);

#ifdef __cplusplus
}
#endif
#endif /* CCAD_H */
