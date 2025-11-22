# ccad

`ccad` is a small library for doing computer aided design (CAD) using a programming language. `ccad` exposes its functions through a C ABI, so it is easy to integrate into other programming languages!

`ccad` was created to enable me to easily make better CAD files using a parametric constructive solid geometry (CSG)-heavy paradigm.

I also hope to use it for FEM and topology optimization work.

## Examples
**Box STL export**

![3D golden cube rendered STL file](assets/cube.png "cube.stl")

```c
Shape box = ccad_box(0.0, 0.0, 0.0,
	1.0, 1.0, 1.0);
ccad_write_stl(box, "box.stl", -1, 0.1);
```

**Box STEP export**

![box STEP file](assets/box.png "box.png")

```c
Shape box = ccad_box(0.0, 0.0, 0.0,
	1.0, 1.0, 1.0);
ccad_write_step(box, "box.step", -1);
```

**Loft STL export**

![loft STL file](assets/loft.png "loft.png")

```c
double r1 = 1.0, h = 4.0;
Shape circle = ccad_circle(0.0, 0.0, r1);
Shape square = ccad_rectangle(0.0, 0.0, 1.0, 1.0);
Shape square_z = ccad_translate(square, 0.0, 0.0, h);
Shape square2_z = ccad_translate(square, 0.0, 0.0, -h);
const Shape loft_shapes[3] = {square2_z, circle, square_z};
Shape loft = ccad_loft(loft_shapes, 3, 1, 0);
ccad_write_stl(loft, "loft.stl", -1, 0.001);
```

## Quick Start

You can use ccad by creating primitives, performing operations on them (boolean, sweeps, rotations, translations, mirroring, etc.), and exporting them.

Here is a basic example of creating a cube step file and saving it:
```C
#include "ccad.h"
#include <stdio.h>

int main(void) {
	/* Create a unit box from (0,0,0) to (1,1,1) */
	Shape box = ccad_box(0.0, 0.0, 0.0,
			      1.0, 1.0, 1.0);

	/* Write the shape to a STEP file */
	if(ccad_write_step(box, "box.step", -1) != 0) {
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

You can view geometry with `f3d`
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
  - `ccad_quadratic_spline_wire(pts, npts)` - create a sequence of quadratic splines defined by endpoints and connecting middle points:
    - `x0 y0 z0 xm1 ym1 zm1 x2 y2 z2  xm3 ym3 zm3 x4 y4 z4 ... `
  - `ccad_face_from_wire(wire)` - build a face from a wire

- **Geometry improvement:**
  - `ccad_simplify(s)` - merge overlapping geometry
  - `ccad_simplify_to_solid(s)` - fill holes and convert to a solid

- **Analysis / diagnostics:**
  - `ccad_bounding_sphere(s, x, y, z, r)` - compute bounding sphere
  - `ccad_volume(s)` - volume of a solid
  - `ccad_surface_area(s)` - surface area of a solid
  - `ccad_centroid(s, cx, cy, cz)` - centroid coordinates
  - `ccad_inertia(s, density, Ixx, Iyy, Izz)` - inertia tensor
  - `ccad_shape_type(s)` - returns 0 = Edge, 1 = Wire, 2 = Face, 3 = Solid, 4 = Other

- **Mesh / export:**
  - `ccad_write_step(s, filename, nlen)` - write STEP file
  - `ccad_write_stl(s, filename, nlen, resolution)` - write STL file
  - `ccad_write_iges(s, filename, nlen)` - write IGES file
  - `ccad_write_obj(s, filename, nlen, resolution)` - write OBJ file

- **Memory Cleanup:**
  - `ccad_free(s)` - release a shape's memory


## Installation
1. First instal dependencies (debian/Ubuntu):
```
sudo apt install libocct*-dev build-essential git
```

2. Download `ccad`
```
git clone https://git.sr.ht/~alecgraves/ccad
cd ccad
```

3. Build, test, and install `ccad`:
```
make
make check
sudo make install
```

(Alternative: To use the LLVM toolchain, you can use these additional arguments:)
```
make CC=clang CXX=clang++ AR=llvm-ar LD=lld
make check CC=clang CXX=clang++ AR=llvm-ar LD=lld
sudo make install
```

## Uninstall

Go to your `ccad` directory and run:
```
sudo make uninstall
```

## Why name it "ccad"?
`ccad` enables constructive solid geometry (CSG) modeling, and it is compatible with the C ABI, so I named it `ccad`.

`ccad` is written in C++ and uses Open CASCADE, a LGPL C++ library, but "cppcad" just doesn't have the same ring. Other names including "mucad", "microcad", "nanocad", and "gigacad" are already taken as well.

## TODO
- [ ] static lib of Open CASCADE instructions
- [ ] more advanced tests

## License

AGPLv3

*`ccad` is meant to be a tool for professionals who want to do mechanical design using software. Feel free to use this tool for your own work, and please share improvements back with the community.*
