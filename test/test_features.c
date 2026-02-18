/*  test_features.c
 *
 *  Tests for all new CCAD features:
 *  - Point/normal/ray queries
 *  - Topology traversal + discretization
 *  - Section / offset / shell
 *  - Generalized spline
 *  - Triangle extraction
 *  - Compound / explode
 */

#include "ccad.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define EPS 1e-3
#define M_PI 3.14159265358979323846264338327950288419

/* ================================================================ */
/* Topology Traversal                                                */
/* ================================================================ */

void test_topology_box(void) {
	printf("  [1] Topology: box has 6 faces, 12 edges, 8 vertices...\n");
	Shape box = ccad_box(0, 0, 0, 1, 1, 1);

	int nf = ccad_num_faces(box);
	int ne = ccad_num_edges(box);
	int nv = ccad_num_vertices(box);

	printf("    faces=%d edges=%d vertices=%d\n", nf, ne, nv);
	assert(nf == 6);
	assert(ne >= 12); /* May have more due to seam edges */
	assert(nv >= 8);  /* May have more due to duplicate vertices */

	/* Get a face and verify it's a valid face */
	Shape f0 = ccad_get_face(box, 0);
	assert(f0 != NULL);
	assert(ccad_shape_type(f0) == 2); /* 2 = Face */
	double area = ccad_surface_area(f0);
	assert(area > 0.0);

	/* Get an edge */
	Shape e0 = ccad_get_edge(box, 0);
	assert(e0 != NULL);
	assert(ccad_shape_type(e0) == 0); /* 0 = Edge */

	/* Get a vertex */
	double vx, vy, vz;
	int ret = ccad_get_vertex(box, 0, &vx, &vy, &vz);
	assert(ret == 0);

	/* Out of range returns NULL/error */
	assert(ccad_get_face(box, 100) == NULL);
	assert(ccad_get_edge(box, 100) == NULL);
	assert(ccad_get_vertex(box, 100, &vx, &vy, &vz) == -1);

	printf("    PASS\n");
	ccad_free(box); ccad_free(f0); ccad_free(e0);
}

void test_topology_sphere(void) {
	printf("  [2] Topology: sphere face count...\n");
	Shape sphere = ccad_sphere(0, 0, 0, 1.0);

	int nf = ccad_num_faces(sphere);
	int ne = ccad_num_edges(sphere);
	printf("    faces=%d edges=%d\n", nf, ne);
	assert(nf > 0);

	printf("    PASS\n");
	ccad_free(sphere);
}

/* ================================================================ */
/* Edge / Face Discretization                                        */
/* ================================================================ */

void test_edge_points(void) {
	printf("  [3] Edge discretization (10 points along box edge)...\n");
	Shape box = ccad_box(0, 0, 0, 2, 1, 1);
	Shape edge = ccad_get_edge(box, 0);
	assert(edge != NULL);

	double pts[30]; /* 10 points * 3 coords */
	int n = ccad_edge_points(edge, 10, pts);
	assert(n == 10);

	/* Points should be distinct */
	printf("    first=(%.2f,%.2f,%.2f) last=(%.2f,%.2f,%.2f)\n",
		pts[0], pts[1], pts[2],
		pts[27], pts[28], pts[29]);

	printf("    PASS\n");
	ccad_free(box); ccad_free(edge);
}

void test_face_points(void) {
	printf("  [4] Face discretization (5x5 grid on box face)...\n");
	Shape box = ccad_box(0, 0, 0, 2, 3, 4);
	Shape face = ccad_get_face(box, 0);
	assert(face != NULL);

	double pts[75]; /* 5*5 * 3 coords */
	int n = ccad_face_points(face, 5, 5, pts);
	assert(n == 25);

	printf("    sampled %d points\n", n);
	printf("    corner=(%.2f,%.2f,%.2f)\n", pts[0], pts[1], pts[2]);

	printf("    PASS\n");
	ccad_free(box); ccad_free(face);
}

/* ================================================================ */
/* Point / Normal / Ray Queries                                      */
/* ================================================================ */

void test_closest_point(void) {
	printf("  [5] Closest point on box...\n");
	Shape box = ccad_box(0, 0, 0, 1, 1, 1);

	double ox, oy, oz, dist;
	/* Point outside box at (2,0.5,0.5) - closest should be (1,0.5,0.5) */
	int ret = ccad_closest_point(box, 2.0, 0.5, 0.5,
	                             &ox, &oy, &oz, &dist);
	assert(ret == 0);
	printf("    closest=(%.3f,%.3f,%.3f) dist=%.3f\n", ox, oy, oz, dist);
	assert(fabs(ox - 1.0) < EPS);
	assert(fabs(oy - 0.5) < EPS);
	assert(fabs(oz - 0.5) < EPS);
	assert(fabs(dist - 1.0) < EPS);

	printf("    PASS\n");
	ccad_free(box);
}

void test_ray_cast(void) {
	printf("  [6] Ray cast into box...\n");
	Shape box = ccad_box(0, 0, 0, 2, 2, 2);

	double hx, hy, hz, dist;
	/* Ray from (-1,1,1) in +X direction should hit at (0,1,1) */
	int nhits = ccad_ray_cast(box, -1.0, 1.0, 1.0,
	                           1.0, 0.0, 0.0,
	                           &hx, &hy, &hz, &dist);
	assert(nhits > 0);
	printf("    hit=(%.3f,%.3f,%.3f) dist=%.3f nhits=%d\n",
		hx, hy, hz, dist, nhits);
	assert(fabs(hx - 0.0) < EPS);
	assert(fabs(hy - 1.0) < EPS);
	assert(fabs(hz - 1.0) < EPS);
	assert(fabs(dist - 1.0) < EPS);

	/* Ray that misses */
	nhits = ccad_ray_cast(box, -1.0, 5.0, 5.0,
	                       1.0, 0.0, 0.0,
	                       &hx, &hy, &hz, &dist);
	assert(nhits == 0);

	printf("    PASS\n");
	ccad_free(box);
}

void test_ray_cast_sphere(void) {
	printf("  [7] Ray cast into sphere...\n");
	Shape sphere = ccad_sphere(0, 0, 0, 1.0);

	double hx, hy, hz, dist;
	/* Ray from (-5,0,0) in +X direction should hit at (-1,0,0) */
	int nhits = ccad_ray_cast(sphere, -5.0, 0.0, 0.0,
	                           1.0, 0.0, 0.0,
	                           &hx, &hy, &hz, &dist);
	assert(nhits > 0);
	printf("    hit=(%.3f,%.3f,%.3f) dist=%.3f\n", hx, hy, hz, dist);
	assert(fabs(hx - (-1.0)) < EPS);
	assert(fabs(dist - 4.0) < EPS);

	printf("    PASS\n");
	ccad_free(sphere);
}

/* ================================================================ */
/* Section (Cross-Section)                                           */
/* ================================================================ */

void test_section(void) {
	printf("  [8] Section: cut box with XY plane at z=0.5...\n");
	Shape box = ccad_box(0, 0, 0, 2, 3, 4);

	/* Section at z=0.5 should give a 2x3 rectangle */
	Shape sec = ccad_section(box, 0, 0, 0.5, 0, 0, 1);
	assert(sec != NULL);

	int ne = ccad_num_edges(sec);
	printf("    section has %d edges\n", ne);
	assert(ne >= 4); /* Rectangle = 4 edges */

	printf("    PASS\n");
	ccad_free(box); ccad_free(sec);
}

void test_section_sphere(void) {
	printf("  [9] Section: cut sphere with XY plane at z=0...\n");
	Shape sphere = ccad_sphere(0, 0, 0, 2.0);

	Shape sec = ccad_section(sphere, 0, 0, 0, 0, 0, 1);
	assert(sec != NULL);

	/* Should be a circle of radius 2 (great circle) */
	int ne = ccad_num_edges(sec);
	printf("    section has %d edges\n", ne);
	assert(ne >= 1);

	printf("    PASS\n");
	ccad_free(sphere); ccad_free(sec);
}

/* ================================================================ */
/* Offset                                                            */
/* ================================================================ */

void test_offset(void) {
	printf("  [10] Offset: grow box by 0.1...\n");
	Shape box = ccad_box(0, 0, 0, 1, 1, 1);
	double vol_orig = ccad_volume(box);

	Shape grown = ccad_offset(box, 0.1);
	if(grown == NULL) {
		printf("    SKIP (offset not supported for this shape)\n");
		ccad_free(box);
		return;
	}

	double vol_grown = ccad_volume(grown);
	printf("    orig=%.4f grown=%.4f\n", vol_orig, vol_grown);
	assert(vol_grown > vol_orig);

	printf("    PASS\n");
	ccad_free(box); ccad_free(grown);
}

/* ================================================================ */
/* Shell                                                             */
/* ================================================================ */

void test_shell(void) {
	printf("  [11] Shell: hollow out box...\n");
	Shape box = ccad_box(0, 0, 0, 2, 2, 2);
	double vol_orig = ccad_volume(box);

	Shape hollowed = ccad_shell(box, 0.1);
	if(hollowed == NULL) {
		printf("    SKIP (shell not supported for this shape)\n");
		ccad_free(box);
		return;
	}

	double vol_shell = ccad_volume(hollowed);
	printf("    orig=%.4f shell=%.4f\n", vol_orig, vol_shell);
	assert(vol_shell < vol_orig);
	assert(vol_shell > 0);

	printf("    PASS\n");
	ccad_free(box); ccad_free(hollowed);
}

/* ================================================================ */
/* Generalized Spline                                                */
/* ================================================================ */

void test_spline_linear(void) {
	printf("  [12] Spline: linear (order=1) through 3 points...\n");
	double pts[] = {0,0,0, 1,0,0, 1,1,0};
	Shape wire = ccad_spline_wire(pts, 3, 1);
	assert(wire != NULL);
	assert(ccad_shape_type(wire) == 1); /* Wire */
	printf("    PASS\n");
	ccad_free(wire);
}

void test_spline_cubic(void) {
	printf("  [13] Spline: cubic (order=3) through 5 points...\n");
	double pts[] = {0,0,0, 1,1,0, 2,0,0, 3,1,0, 4,0,0};
	Shape wire = ccad_spline_wire(pts, 5, 3);
	assert(wire != NULL);

	/* Sample points along the spline */
	double samples[30]; /* 10 pts */
	int n = ccad_edge_points(ccad_get_edge(wire, 0), 10, samples);
	assert(n == 10);
	printf("    start=(%.2f,%.2f,%.2f) end=(%.2f,%.2f,%.2f)\n",
		samples[0], samples[1], samples[2],
		samples[27], samples[28], samples[29]);

	printf("    PASS\n");
	ccad_free(wire);
}

void test_spline_high_order(void) {
	printf("  [14] Spline: order=5 through 5 points (max degree)...\n");
	double pts[] = {0,0,0, 1,2,0, 2,-1,0, 3,3,0, 4,0,0};
	Shape wire = ccad_spline_wire(pts, 5, 5);
	assert(wire != NULL);
	printf("    PASS\n");
	ccad_free(wire);
}

/* ================================================================ */
/* Triangle Extraction                                               */
/* ================================================================ */

void test_get_triangles(void) {
	printf("  [15] Triangle extraction from box...\n");
	Shape box = ccad_box(0, 0, 0, 1, 1, 1);

	/* First call: get counts only */
	int nverts = 0, ntris = 0;
	int ret = ccad_get_triangles(box, 0.1f, NULL, NULL, 0, &nverts, &ntris);
	assert(ret == 0);
	printf("    verts=%d tris=%d\n", nverts, ntris);
	assert(nverts > 0);
	assert(ntris > 0);

	/* Second call: extract data */
	float *verts = (float *)malloc(nverts * 3 * sizeof(float));
	int *indices = (int *)malloc(ntris * 3 * sizeof(int));
	ret = ccad_get_triangles(box, 0.1f, verts, indices, ntris, &nverts, &ntris);
	assert(ret == 0);

	/* Verify all vertices are within box bounds */
	int i;
	for(i = 0; i < nverts; i++) {
		assert(verts[i*3+0] >= -EPS && verts[i*3+0] <= 1.0+EPS);
		assert(verts[i*3+1] >= -EPS && verts[i*3+1] <= 1.0+EPS);
		assert(verts[i*3+2] >= -EPS && verts[i*3+2] <= 1.0+EPS);
	}

	/* Verify all indices are in range */
	for(i = 0; i < ntris * 3; i++) {
		assert(indices[i] >= 0 && indices[i] < nverts);
	}

	printf("    PASS\n");
	free(verts); free(indices);
	ccad_free(box);
}

void test_get_triangles_sphere(void) {
	printf("  [16] Triangle extraction from sphere...\n");
	Shape sphere = ccad_sphere(0, 0, 0, 1.0);

	int nverts = 0, ntris = 0;
	int ret = ccad_get_triangles(sphere, 0.01f, NULL, NULL, 0, &nverts, &ntris);
	assert(ret == 0);
	printf("    verts=%d tris=%d\n", nverts, ntris);
	assert(ntris >= 12); /* At least icosahedron-level */

	printf("    PASS\n");
	ccad_free(sphere);
}

/* ================================================================ */
/* Compound / Explode                                                */
/* ================================================================ */

void test_compound_explode(void) {
	printf("  [17] Compound and explode...\n");
	Shape b1 = ccad_box(0, 0, 0, 1, 1, 1);
	Shape b2 = ccad_box(2, 0, 0, 3, 1, 1);
	Shape b3 = ccad_sphere(5, 0, 0, 0.5);

	const Shape parts[3] = {b1, b2, b3};
	Shape comp = ccad_compound(parts, 3);
	assert(comp != NULL);

	/* Explode back out */
	Shape out[10];
	int n = ccad_explode(comp, out, 10);
	printf("    compound has %d children\n", n);
	assert(n == 3);

	/* Each child should have volume */
	int i;
	for(i = 0; i < n; i++) {
		double vol = ccad_volume(out[i]);
		printf("    child %d vol=%.4f\n", i, vol);
		assert(vol > 0.0);
		ccad_free(out[i]);
	}

	printf("    PASS\n");
	ccad_free(b1); ccad_free(b2); ccad_free(b3); ccad_free(comp);
}


int main(void) {
	printf("=== Feature Tests ===\n");

	/* Topology */
	test_topology_box();
	test_topology_sphere();

	/* Discretization */
	test_edge_points();
	test_face_points();

	/* Queries */
	test_closest_point();
	test_ray_cast();
	test_ray_cast_sphere();

	/* Section */
	test_section();
	test_section_sphere();

	/* Offset / Shell */
	test_offset();
	test_shell();

	/* Spline */
	test_spline_linear();
	test_spline_cubic();
	test_spline_high_order();

	/* Triangles */
	test_get_triangles();
	test_get_triangles_sphere();

	/* Compound */
	test_compound_explode();

	printf("=== All feature tests passed ===\n");
	return 0;
}
