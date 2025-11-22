/*  test_box.c
 *
 *  Simple test program that uses the CCAD API to read a box
 *  and verify its center and volume.
 *
 *  The program will read several box model files.
 */

#include "ccad.h"
#include <stdio.h>
#include <math.h>
#include <assert.h>

#define EPS 1e-5

int main(void) {
	double cx, cy, cz, vol;
	int ret;
	Shape boxStl, boxStep, boxIges, boxObj;

	/* Write the shape to an STL file */
	if((boxStl=ccad_read_stl("box.stl", -1)) == 0) {
		fprintf(stderr, "Error: could not read STL file.\n");
		return 1;
	}

	vol = ccad_volume(boxStl);
	assert(fabs(vol - 1.0) < EPS);
	ret = ccad_centroid(boxStl, &cx, &cy, &cz);
	assert(ret == 0);
	assert(fabs(cx - 0.5) < EPS);
	assert(fabs(cy - 0.5) < EPS);
	assert(fabs(cz - 0.5) < EPS);
	printf("Box read successfully from 'box.stl'.\n");

	if((boxStep = ccad_read_step("box.step", -1)) == 0) {
		fprintf(stderr, "Error: could not read STEP file.\n");
		return 1;
	}
	vol = ccad_volume(boxStep);
	assert(fabs(vol - 1.0) < EPS);
	ret = ccad_centroid(boxStep, &cx, &cy, &cz);
	assert(ret == 0);
	assert(fabs(cx - 0.5) < EPS);
	assert(fabs(cy - 0.5) < EPS);
	assert(fabs(cz - 0.5) < EPS);
	printf("Box read successfully from 'box.step'.\n");

	if((boxIges = ccad_read_iges("box.iges", -1)) == 0) {
		fprintf(stderr, "Error: could not read IGES file.\n");
		return 1;
	}
	vol = ccad_volume(boxIges);
	assert(fabs(vol - 1.0) < EPS);
	ret = ccad_centroid(boxIges, &cx, &cy, &cz);
	assert(ret == 0);
	assert(fabs(cx - 0.5) < EPS);
	assert(fabs(cy - 0.5) < EPS);
	assert(fabs(cz - 0.5) < EPS);
	printf("Box read successfully from 'box.iges'.\n");

	if((boxObj = ccad_read_obj("box.obj", -1)) == 0) {
		fprintf(stderr, "Error: could not read OBJ file.\n");
		return 1;
	}
	vol = ccad_volume(boxObj);
	assert(fabs(vol - 1.0) < EPS);
	ret = ccad_centroid(boxObj, &cx, &cy, &cz);
	assert(ret == 0);
	assert(fabs(cx - 0.5) < EPS);
	assert(fabs(cy - 0.5) < EPS);
	assert(fabs(cz - 0.5) < EPS);
	printf("Box read successfully from 'box.obj'.\n");

	/* No clean up - would need to free: */
	ccad_free(boxStl);
	ccad_free(boxStep);
	ccad_free(boxIges);
	ccad_free(boxObj);

	return 0;
}
