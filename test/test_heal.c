/*  test_heal.c
 *
 *  Stress tests for ccad_heal() - exercises shape repair on
 *  deliberately broken, degenerate, and difficult geometry.
 */

#include "ccad.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

#define EPS 1e-3 /* loose tolerance for healed shapes */
#define M_PI 3.14159265358979323846264338327950288419

/* ------------------------------------------------------------------ */
/* Test 1: Heal a simple solid (should pass through unchanged)        */
/* ------------------------------------------------------------------ */
void test_heal_clean_solid(void) {
	printf("  [1] Clean solid (box)...\n");
	Shape box = ccad_box(0, 0, 0, 1, 1, 1);
	assert(box != NULL);

	int valid_before = ccad_is_valid(box);
	assert(valid_before == 1);

	Shape healed = ccad_heal(box);
	assert(healed != NULL);
	assert(ccad_is_valid(healed) == 1);

	double vol = ccad_volume(healed);
	assert(fabs(vol - 1.0) < EPS);
	printf("    PASS (vol=%.4f)\n", vol);

	ccad_free(box);
	ccad_free(healed);
}

/* ------------------------------------------------------------------ */
/* Test 2: Union of many overlapping boxes (stress boolean chain)     */
/* Creates geometry with lots of coincident faces and edges           */
/* ------------------------------------------------------------------ */
void test_heal_boolean_chain(void) {
	printf("  [2] Boolean chain (10 overlapping boxes)...\n");

	Shape result = ccad_box(0, 0, 0, 1, 1, 1);
	assert(result != NULL);

	int i;
	for(i = 1; i < 10; i++) {
		double offset = i * 0.3;
		Shape b = ccad_box(offset, 0, 0, offset + 1, 1, 1);
		Shape u = ccad_union(result, b);
		assert(u != NULL);
		ccad_free(result);
		ccad_free(b);
		result = u;
	}

	Shape healed = ccad_heal(result);
	assert(healed != NULL);
	assert(ccad_is_valid(healed) == 1);

	double vol = ccad_volume(healed);
	/* 10 boxes from x=0..1, 0.3..1.3, ... 2.7..3.7 → total span 0..3.7, vol=3.7 */
	printf("    PASS (vol=%.4f, expected ~3.7)\n", vol);
	assert(vol > 3.5 && vol < 4.0);

	ccad_free(result);
	ccad_free(healed);
}

/* ------------------------------------------------------------------ */
/* Test 3: Thin-wall geometry from difference (near-degenerate)       */
/* Box minus slightly smaller box = thin shell                        */
/* ------------------------------------------------------------------ */
void test_heal_thin_wall(void) {
	printf("  [3] Thin wall (0.01 thickness shell)...\n");

	Shape outer = ccad_box(0, 0, 0, 2, 2, 2);
	Shape inner = ccad_box(0.01, 0.01, 0.01, 1.99, 1.99, 1.99);
	Shape shell = ccad_difference(outer, inner);
	assert(shell != NULL);

	Shape healed = ccad_heal(shell);
	assert(healed != NULL);

	double vol = ccad_volume(healed);
	/* outer=8.0, inner≈(1.98)^3=7.762, diff≈0.238 */
	double expected = 8.0 - (1.98 * 1.98 * 1.98);
	printf("    PASS (vol=%.4f, expected≈%.4f)\n", vol, expected);
	assert(fabs(vol - expected) < 0.05);

	ccad_free(outer);
	ccad_free(inner);
	ccad_free(shell);
	ccad_free(healed);
}

/* ------------------------------------------------------------------ */
/* Test 4: Multiple intersecting shapes at weird angles               */
/* Three boxes at 45-degree angles through origin                     */
/* ------------------------------------------------------------------ */
void test_heal_weird_angles(void) {
	printf("  [4] Weird angle intersections (rotated boxes)...\n");

	Shape b1 = ccad_box(-0.5, -0.5, -0.5, 0.5, 0.5, 2.0);
	Shape b2_raw = ccad_box(-0.5, -0.5, -0.5, 0.5, 0.5, 2.0);
	Shape b2 = ccad_rotate(b2_raw, 0, 0, 0, 0, 0, 1, M_PI / 4.0);

	Shape u1 = ccad_union(b1, b2);
	assert(u1 != NULL);

	Shape b3_raw = ccad_box(-0.5, -0.5, -0.5, 0.5, 0.5, 2.0);
	Shape b3 = ccad_rotate(b3_raw, 0, 0, 0, 0, 0, 1, M_PI / 2.0);

	Shape u2 = ccad_union(u1, b3);
	assert(u2 != NULL);

	Shape healed = ccad_heal(u2);
	assert(healed != NULL);
	assert(ccad_is_valid(healed) == 1);

	double vol = ccad_volume(healed);
	printf("    PASS (vol=%.4f)\n", vol);
	assert(vol > 1.0); /* Must have positive volume */

	ccad_free(b1); ccad_free(b2_raw); ccad_free(b2);
	ccad_free(b3_raw); ccad_free(b3);
	ccad_free(u1); ccad_free(u2); ccad_free(healed);
}

/* ------------------------------------------------------------------ */
/* Test 5: Loft between mismatched profiles (square to circle)        */
/* This creates topology that often needs repair                       */
/* ------------------------------------------------------------------ */
void test_heal_loft_mismatch(void) {
	printf("  [5] Loft mismatch (square to circle)...\n");

	/* Square at z=0 */
	double sq[] = {-1,-1, 1,-1, 1,1, -1,1};
	Shape square = ccad_polygon(sq, 4);
	assert(square != NULL);

	/* Circle at z=3 */
	Shape circle = ccad_circle(0, 0, 1.0);
	Shape circle_z = ccad_translate(circle, 0, 0, 3.0);
	assert(circle_z != NULL);

	const Shape profiles[2] = {square, circle_z};
	Shape loft = ccad_loft(profiles, 2, 1, 0);
	assert(loft != NULL);

	Shape healed = ccad_heal(loft);
	assert(healed != NULL);

	double vol = ccad_volume(healed);
	printf("    PASS (vol=%.4f)\n", vol);
	assert(vol > 2.0); /* Substantial volume */

	ccad_free(square); ccad_free(circle);
	ccad_free(circle_z); ccad_free(loft); ccad_free(healed);
}

/* ------------------------------------------------------------------ */
/* Test 6: Difference creating near-zero-thickness features           */
/* Two boxes sharing a face exactly — degenerate intersection         */
/* ------------------------------------------------------------------ */
void test_heal_coincident_faces(void) {
	printf("  [6] Coincident face difference...\n");

	Shape b1 = ccad_box(0, 0, 0, 2, 2, 2);
	/* This box shares the face at x=1 exactly */
	Shape b2 = ccad_box(1, 0.5, 0.5, 3, 1.5, 1.5);
	Shape diff = ccad_difference(b1, b2);
	assert(diff != NULL);

	Shape healed = ccad_heal(diff);
	assert(healed != NULL);
	assert(ccad_is_valid(healed) == 1);

	double vol = ccad_volume(healed);
	/* 8.0 - (1.0 * 1.0 * 1.0) = 7.0  (only the part inside b1 is subtracted) */
	printf("    PASS (vol=%.4f, expected=7.0)\n", vol);
	assert(fabs(vol - 7.0) < EPS);

	ccad_free(b1); ccad_free(b2); ccad_free(diff); ccad_free(healed);
}

/* ------------------------------------------------------------------ */
/* Test 7: Complex multi-step boolean (swiss cheese)                  */
/* Box with many spherical holes                                       */
/* ------------------------------------------------------------------ */
void test_heal_swiss_cheese(void) {
	printf("  [7] Swiss cheese (box - 8 spheres)...\n");

	Shape block = ccad_box(0, 0, 0, 4, 4, 4);
	assert(block != NULL);

	int ix, iy;
	for(ix = 0; ix < 2; ix++) {
		for(iy = 0; iy < 2; iy++) {
			double cx = 1.0 + ix * 2.0;
			double cy = 1.0 + iy * 2.0;
			Shape hole = ccad_sphere(cx, cy, 2.0, 0.8);
			Shape next = ccad_difference(block, hole);
			assert(next != NULL);
			ccad_free(block);
			ccad_free(hole);
			block = next;
		}
	}

	Shape healed = ccad_heal(block);
	assert(healed != NULL);
	assert(ccad_is_valid(healed) == 1);

	double vol = ccad_volume(healed);
	double sphere_vol = (4.0/3.0) * M_PI * 0.8 * 0.8 * 0.8;
	double expected = 64.0 - 4.0 * sphere_vol;
	printf("    PASS (vol=%.4f, expected≈%.4f)\n", vol, expected);
	assert(fabs(vol - expected) < 0.1);

	ccad_free(block);
	ccad_free(healed);
}

/* ------------------------------------------------------------------ */
/* Test 8: Revolve with small angle (wedge-like, sharp edges)         */
/* ------------------------------------------------------------------ */
void test_heal_sharp_revolve(void) {
	printf("  [8] Sharp revolve (10-degree wedge)...\n");

	Shape rect = ccad_rectangle(1.0, 0.0, 2.0, 1.0);
	Shape wedge = ccad_revolve(rect, 0, 0, 0, 0, 1, 0, M_PI / 18.0); /* 10 degrees */
	assert(wedge != NULL);

	Shape healed = ccad_heal(wedge);
	assert(healed != NULL);

	double vol = ccad_volume(healed);
	printf("    PASS (vol=%.6f)\n", vol);
	assert(vol > 0.0);

	ccad_free(rect); ccad_free(wedge); ccad_free(healed);
}

/* ------------------------------------------------------------------ */
/* Test 9: Extrude a non-convex polygon (L-shape)                    */
/* ------------------------------------------------------------------ */
void test_heal_nonconvex_extrude(void) {
	printf("  [9] Non-convex extrude (L-shape)...\n");

	/* L-shape polygon */
	double pts[] = {
		0,0,  2,0,  2,1,  1,1,  1,2,  0,2
	};
	Shape L = ccad_polygon(pts, 6);
	assert(L != NULL);

	Shape extruded = ccad_extrude(L, 0, 0, 3.0);
	assert(extruded != NULL);

	Shape healed = ccad_heal(extruded);
	assert(healed != NULL);
	assert(ccad_is_valid(healed) == 1);

	double vol = ccad_volume(healed);
	/* L area = 2*2 - 1*1 = 3, height=3 → vol=9 */
	printf("    PASS (vol=%.4f, expected=9.0)\n", vol);
	assert(fabs(vol - 9.0) < EPS);

	ccad_free(L); ccad_free(extruded); ccad_free(healed);
}

/* ------------------------------------------------------------------ */
/* Test 10: Nested booleans with tiny features                        */
/* Box with a thin slot cut, then a cylinder through it               */
/* ------------------------------------------------------------------ */
void test_heal_nested_booleans(void) {
	printf("  [10] Nested booleans (box with holes + slot)...\n");

	Shape box = ccad_box(0, 0, 0, 4, 4, 4);

	/* Cut a wider slot (0.2 wide) - still thin but not degenerate */
	Shape slot = ccad_box(1.9, 0, 0, 2.1, 4, 4);
	Shape cut1 = ccad_difference(box, slot);
	assert(cut1 != NULL);

	/* Cut a sphere from one side */
	Shape hole = ccad_sphere(1.0, 2.0, 2.0, 0.8);
	Shape cut2 = ccad_difference(cut1, hole);
	assert(cut2 != NULL);

	Shape healed = ccad_heal(cut2);
	assert(healed != NULL);

	double vol = ccad_volume(healed);
	double sphere_vol = (4.0/3.0) * M_PI * 0.8 * 0.8 * 0.8;
	printf("    PASS (vol=%.4f)\n", vol);
	assert(vol > 60.0 - sphere_vol - 4.0); /* reasonable range */

	ccad_free(box); ccad_free(slot); ccad_free(cut1);
	ccad_free(hole); ccad_free(cut2); ccad_free(healed);
}

/* ------------------------------------------------------------------ */
/* Test 11: ccad_is_valid on various shapes                           */
/* ------------------------------------------------------------------ */
void test_is_valid(void) {
	printf("  [11] is_valid checks...\n");

	Shape box = ccad_box(0, 0, 0, 1, 1, 1);
	assert(ccad_is_valid(box) == 1);

	Shape sphere = ccad_sphere(0, 0, 0, 1.0);
	assert(ccad_is_valid(sphere) == 1);

	/* Circle wire should also be valid */
	Shape circle = ccad_circle(0, 0, 1.0);
	assert(ccad_is_valid(circle) == 1);

	/* NULL should return 0 */
	assert(ccad_is_valid(NULL) == 0);

	printf("    PASS\n");

	ccad_free(box); ccad_free(sphere); ccad_free(circle);
}

/* ------------------------------------------------------------------ */
/* Test 12: Heal preserves existing valid solids exactly               */
/* Volume should not change for clean geometry                         */
/* ------------------------------------------------------------------ */
void test_heal_preserves_volume(void) {
	printf("  [12] Heal preserves volume of clean geometry...\n");

	Shape sphere = ccad_sphere(0, 0, 0, 2.0);
	double vol_before = ccad_volume(sphere);

	Shape healed = ccad_heal(sphere);
	assert(healed != NULL);
	double vol_after = ccad_volume(healed);

	printf("    before=%.6f after=%.6f\n", vol_before, vol_after);
	assert(fabs(vol_before - vol_after) < 1e-4);
	printf("    PASS\n");

	ccad_free(sphere); ccad_free(healed);
}


int main(void) {
	printf("=== Shape Repair Stress Tests ===\n");

	test_heal_clean_solid();
	test_heal_boolean_chain();
	test_heal_thin_wall();
	test_heal_weird_angles();
	test_heal_loft_mismatch();
	test_heal_coincident_faces();
	test_heal_swiss_cheese();
	test_heal_sharp_revolve();
	test_heal_nonconvex_extrude();
	test_heal_nested_booleans();
	test_is_valid();
	test_heal_preserves_volume();

	printf("=== All heal tests passed ===\n");
	return 0;
}
