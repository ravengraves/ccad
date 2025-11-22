# ccad 

mucad is a small C-ABI-library computer aided design (CAD) package.

It was created to enable me to easily make better CAD files using a parametric constructive solid geometry (CSG) paradigm.

I also hope to use it in FEM and topology optimization.

## Examples
**Cube STL**

![3d golden cube rendered STL file](assets/cube.png "cube.stl")

```c
Shape box = ccad_box(0.0, 0.0, 0.0,
	1.0, 1.0, 1.0);
ccad_write_stl(box, "box.stl", -1, 0.1);
```

**Cube STEP**

![box STEP file](assets/box.png "box.png")

```c
Shape box = ccad_box(0.0, 0.0, 0.0,
	1.0, 1.0, 1.0);
ccad_write_step(box, "box.step", -1);
```

**Loft STL**

![loft STL file](assets/loft.png "loft.png")

```c
double r1 = 1.0, h = 4.0;
	Shape circle = ccad_circle(0.0, 0.0, r1);
Shape square = ccad_rectangle(0.0, 0.0, 1.0, 1.0);
Shape square_z = ccad_translate(square, 0.0, 0.0, h);
Shape square2_z = ccad_translate(square, 0.0, 0.0, -h);
const Shape loft_shapes[3] = {square2_z, circle, square_z};
Shape loft = ccad_loft(loft_shapes, 3, 1, 0);
ccad_write_stl(loft, "loft.step", -1, 0.001);
```

## Quick Start

You can use ccad by creating primitives, performing operations on them (boolean, sweeps, rotations, translations, mirroring, etc.), and exporting them.

Here is a basic example of creatig a cube step file ans saving it:
```C
#include "mucad.h"
#include <stdio.h>

int main(void) {
	/* Create a unit box from (0,0,0) to (1,1,1) */
	Shape box = mucad_box(0.0, 0.0, 0.0,
			      1.0, 1.0, 1.0);

	/* Write the shape to a STEP file */
	if(mucad_write_step(box, "box.step", -1, 0.1) != 0) {
		fprintf(stderr, "Error: could not write STEP file.\n");
		return 1;
	}
}
```

Here is how you can compile a test program that does the same, but exports in more formats:

```sh
gcc -o box test/test_box.c $(pkg-config --cflags --libs ccad)
./box
```

output:
```
Box written successfully to 'box.stl'.
...
Box written successfully to 'box.step'.
Box written successfully to 'box.obj'.
Box written successfully to 'box.iges'.
```

You can view geomtetry with `f3d`
```
f3d box.step
```

## Supported Operations
**CCAD Library - High-level Actions**

- **Shape creation:**
  - `ccad_circle(cx, cy, radius)` - 2-D circle
  - `ccad_rectangle(x1, y1, x2, y2)` - 2-D rectangle
  - `ccad_triangle(x1, y1, x2, y2, x3, y3)` - 2-D triangle
  - `ccad_polygon(pts, npts)` - arbitrary polygon from an array of points
  - `ccad_sphere(cx, cy, cz, radius)` - 3-D sphere
  - `ccad_box(x1, y1, z1, x2, y2, z2)` - rectangular prism
  - `ccad_cylinder(cx, cy, cz, r, h)` - right circular cylinder
  - `ccad_cone(cx, cy, cz, r1, r2, h)` - right circular cone
  - `ccad_torus(cx, cy, cz, R, r)` - torus
  - `ccad_arc(x1, y1, x2, y2, x3, y3)` - circular arc

- **Transformations:**
  - `ccad_translate(s, dx, dy, dz)` - move shape by a vector
  - `ccad_rotate(s, ax, ay, az, ux, uy, uz, angle)` - rotate about an axis
  - `ccad_scale(s, sx, sy, sz)` - scale non-uniformly
  - `ccad_mirror(s, ax, ay, az, ux, uy, uz)` - mirror across a plane
  - `ccad_transform(s, mat[16])` - 4\*4 transformation matrix

- **Boolean / set operations:**
  - `ccad_union(a, b)` - merge two shapes
  - `ccad_difference(a, b)` - subtract `b` from `a`

- **Extrude / sweep / revolve / loft:**
  - `ccad_extrude(shape2d, ux, uy, uz)` - extrude a 2-D shape along a vector
  - `ccad_sweep(profile, path)` - sweep a profile along a path
  - `ccad_revolve(s, ax, ay, az, ux, uy, uz, angle)` - revolve around an axis
  - `ccad_loft(shapes, n, solid, ruled)` - loft through a sequence of shapes

- **Advanced primitives:**
  - `ccad_quadratic_spline_wire(pts, npts)` - create a sequence of splines defined by endponts and middle control points x1 y1 z1 xm ym zm x2 y2 z2  ...
  - `ccad_face_from_wire(wire)` - build a face from a wire

- **Mesh / export:**
  - `ccad_write_step(s, filename, nlen)` - write STEP file
  - `ccad_write_stl(s, filename, nlen, resolution)` - write STL file
  - `ccad_write_iges(s, filename, nlen)` - write IGES file
  - `ccad_write_obj(s, filename, nlen, resolution)` - write OBJ file

- **Shape cleanup:**
  - `ccad_simplify(s)` - merge overlapping geometry
  - `ccad_simplify_to_solid(s)` - fill holes and convert to a solid

- **Analysis / diagnostics:**
  - `ccad_bounding_sphere(s, x, y, z, r)` - compute bounding sphere
  - `ccad_volume(s)` - volume of a solid
  - `ccad_surface_area(s)` - surface area of a solid
  - `ccad_centroid(s, cx, cy, cz)` - centroid coordinates
  - `ccad_inertia(s, density, Ixx, Iyy, Izz)` - inertia tensor

- **Shape type:**
  - `ccad_shape_type(s)` - returns 0 = Edge, 1 = Wire, 2 = Face, 3 = Solid, 4 = Other

- **Cleanup:**
  - `ccad_free(s)` - release a shape's memory


## Installation
```
make
make check
sudo make install
```

or llvm
```
make CC=clang CXX=clang++ AR=llvm-ar LD=lld
make check CC=clang CXX=clang++ AR=llvm-ar LD=lld
sudo make install
```

## Uninstall

```
sudo make uninstall
```

## Why "ccad"?
ccad enables constructive solid geometry (CSG) modeling, and it is compatible with the C ABI, so I named it ccad.

It is written in C++ and uses Open CASCADE, a C++ library, but "cppcad" just doesn't have the same ring. the name "microcad" was already taken as well.

## TODO
- [ ] static lib of Open CASCADE instructions
- [ ] more advanced tests?
