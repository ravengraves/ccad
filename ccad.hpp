#ifndef CCAD_HPP
#define CCAD_HPP

#include <stddef.h>

/* Opaque handle - the implementation keeps it as a TopoDS_Shape* */
typedef void *Shape;

/* ---- shape creation -------------------------------------------------- */
Shape ccadcpp_circle(double cx, double cy, double radius);
Shape ccadcpp_rectangle(double x1, double y1, double x2, double y2);
Shape ccadcpp_triangle(double x1, double y1, double x2, double y2, double x3, double y3);
Shape ccadcpp_polygon(const double *pts, size_t npts);

Shape ccadcpp_sphere(double cx, double cy, double cz, double radius);
Shape ccadcpp_box(double x1, double y1, double z1, double x2, double y2, double z2);

/* ---- transformations ------------------------------------------------- */
Shape ccadcpp_translate(Shape s, double dx, double dy, double dz);
Shape ccadcpp_rotate(Shape s, double ax, double ay, double az,
		      double ux, double uy, double uz, double angle);
Shape ccadcpp_scale(Shape s, double sx, double sy, double sz);
Shape ccadcpp_mirror(Shape s, double ax, double ay, double az,
		      double ux, double uy, double uz);
Shape ccadcpp_transform(Shape s, const double mat[16]);

/* ---- boolean / set ops --------------------------------------------- */
Shape ccadcpp_union(Shape a, Shape b);
Shape ccadcpp_difference(Shape a, Shape b);
Shape ccadcpp_intersection(Shape a, Shape b);

/* ---- extrude / sweep / revolve / loft ------------------------------ */
Shape ccadcpp_extrude(Shape shape2d, double ux, double uy, double uz);
Shape ccadcpp_sweep(Shape profile, Shape path);
Shape ccadcpp_revolve(Shape s, double ax, double ay, double az,
		       double ux, double uy, double uz, double angle);
Shape ccadcpp_loft(const Shape *shapes, size_t n, bool solid, bool ruled);

/* ---- advanced primitives ------------------------------------------- */
Shape ccadcpp_quadratic_spline_wire(const double *pts, size_t npts);
Shape ccadcpp_spline_wire(const double *pts, size_t npts, int order);
Shape ccadcpp_face_from_wire(Shape wire);

/* ---- geometry cleanup ---------------------------------------------- */
Shape ccadcpp_simplify(const Shape s);
Shape ccadcpp_simplify_to_solid(const Shape s);
Shape ccadcpp_heal(Shape s);
int   ccadcpp_is_valid(Shape s);

/* ---- section / offset / shell -------------------------------------- */
Shape ccadcpp_section(Shape s, double px, double py, double pz,
                      double nx, double ny, double nz);
Shape ccadcpp_offset(Shape s, double distance);
Shape ccadcpp_shell(Shape s, double thickness);

/* ---- topology traversal -------------------------------------------- */
int   ccadcpp_num_faces(Shape s);
Shape ccadcpp_get_face(Shape s, int index);
int   ccadcpp_num_edges(Shape s);
Shape ccadcpp_get_edge(Shape s, int index);
int   ccadcpp_num_vertices(Shape s);
int   ccadcpp_get_vertex(Shape s, int index, double *x, double *y, double *z);

/* ---- discretization ------------------------------------------------ */
int ccadcpp_edge_points(Shape edge, int npts, double *out_xyz);
int ccadcpp_face_points(Shape face, int nu, int nv, double *out_xyz);

/* ---- point / normal / ray queries ---------------------------------- */
int ccadcpp_closest_point(Shape s, double px, double py, double pz,
                          double *ox, double *oy, double *oz, double *dist);
int ccadcpp_ray_cast(Shape s, double ox, double oy, double oz,
                     double dx, double dy, double dz,
                     double *hx, double *hy, double *hz, double *dist);
int ccadcpp_surface_normal(Shape face, double u, double v,
                           double *nx, double *ny, double *nz);

/* ---- triangle extraction ------------------------------------------- */
int ccadcpp_get_triangles(Shape s, float resolution,
                          float *verts, int *indices,
                          int max_tris, int *out_nverts, int *out_ntris);

/* ---- compound / explode -------------------------------------------- */
Shape ccadcpp_compound(const Shape *shapes, size_t n);
int   ccadcpp_explode(Shape compound, Shape *out, size_t max_out);

/* ---- implicit function evaluation ---------------------------------- */
typedef float (*ccad_implicit_fn)(double x, double y, double z, void *user_data);
Shape ccadcpp_eval_implicit(ccad_implicit_fn fn, void *user_data,
                            double x_min, double y_min, double z_min,
                            double x_max, double y_max, double z_max,
                            double cell_size);

/* ---- mesh cleanup -------------------------------------------------- */
Shape ccadcpp_mesh_clean(Shape s, double min_volume_fraction);

/* ---- analysis / diagnostics ---------------------------------------- */
int ccadcpp_bounding_sphere(Shape s, double *x, double *y, double *z,
			     double *r);
double ccadcpp_volume(Shape s);
double ccadcpp_surface_area(Shape s);
int ccadcpp_centroid(Shape s, double *cx, double *cy, double *cz);
int ccadcpp_inertia(Shape s, double density,
		     double *Ixx, double *Iyy, double *Izz);

// 0 = Edge, 1 = Wire, 2 = Face, 3 = Solid, 4 = Other
int ccadcpp_shape_type(Shape s);

/* ---- mesh / export / import ----------------------------------------- */
int ccadcpp_write_step(Shape s, const char *filename);
int ccadcpp_write_stl(Shape s, const char *filename, float resolution);
int ccadcpp_write_iges(Shape s, const char *filename);
int ccadcpp_write_obj(Shape s, const char *filename, float resolution);

int ccadcpp_stl_buffer_size(Shape s, float resolution);
int ccadcpp_write_stl_to_buffer(Shape s, char *buffer, int buffer_size, float resolution);

Shape ccadcpp_read_step(const char *filename);
Shape ccadcpp_read_stl(const char *filename);
Shape ccadcpp_read_iges(const char *filename);
Shape ccadcpp_read_obj(const char *filename);

/* ---- cleanup -------------------------------------------------------- */
void ccadcpp_free(Shape s);

#endif /* CCAD_HPP */
