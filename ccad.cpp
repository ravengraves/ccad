// ccad.cpp - implements ccad.h using Open CASCADE

#include "ccad.h"

// Standard C++ headers
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <unordered_map>
#include <vector>
#include <array>

// OCCT core geometry & topology
#include <BRepBuilderAPI_FindPlane.hxx>
#include <BRepBuilderAPI_GTransform.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <BRepBuilderAPI_Sewing.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepPrimAPI_MakeRevol.hxx>
#include <BRepPrimAPI_MakeSphere.hxx>
#include <BRepTools_WireExplorer.hxx>

#include <TopExp_Explorer.hxx>
// #include <TopTools_HSequenceOfShape.hxx> // Removed - not available in OCCT 7.8+
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Shape.hxx>
#include <TopoDS_Wire.hxx>
#include <NCollection_Sequence.hxx>
typedef NCollection_Sequence<TopoDS_Shape> TopTools_SequenceOfShape;

// OCCT boolean operations
#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Fuse.hxx>

// OCCT extrusion, loft & sweep
#include <BRepFill_CompatibleWires.hxx>
#include <BRepOffsetAPI_MakeFilling.hxx>
#include <BRepOffsetAPI_MakePipeShell.hxx>
#include <BRepOffsetAPI_ThruSections.hxx> // needed for loft

// OCCT meshing & file IO
#include <BRepMesh_IncrementalMesh.hxx>
#include <IGESControl_Writer.hxx>
#include <STEPControl_Writer.hxx>
#include <StlAPI_Writer.hxx>
#include <IGESControl_Reader.hxx>
#include <STEPControl_Reader.hxx>
#include <StlAPI_Reader.hxx>

// OCCT geometry utilities
#include <Geom_BSplineCurve.hxx>
// #include <TColStd_Array1OfInteger.hxx>  // Removed in OCCT 7.8+
// #include <TColStd_Array1OfReal.hxx>     // Removed in OCCT 7.8+
#include <NCollection_Array1.hxx>
#include <Standard_TypeDef.hxx>

// Compatibility typedefs for newer OCCT versions
typedef NCollection_Array1<Standard_Integer> TColStd_Array1OfInteger;
typedef NCollection_Array1<Standard_Real> TColStd_Array1OfReal;

// #include <TColgp_Array1OfPnt.hxx>  // Removed in OCCT 7.8+
#include <gp_Pnt.hxx>
typedef NCollection_Array1<gp_Pnt> TColgp_Array1OfPnt;

#include <gp_Ax1.hxx>
#include <gp_Ax2.hxx>
#include <gp_GTrsf.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>
#include <gp_Pln.hxx>

// OCCT analysis & repair
#include <BRepAdaptor_CompCurve.hxx>
#include <BRepBndLib.hxx>
#include <BRepGProp.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <Poly_Triangulation.hxx>
#include <Precision.hxx>
#include <ShapeAnalysis_FreeBounds.hxx>
#include <ShapeFix_Shape.hxx>
#include <ShapeFix_Solid.hxx>
#include <ShapeFix_Shell.hxx>
#include <ShapeFix_Face.hxx>
#include <ShapeFix_Wire.hxx>
#include <ShapeFix_Wireframe.hxx>
#include <ShapeUpgrade_UnifySameDomain.hxx>
#include <Standard_Boolean.hxx>

// OCCT for queries, topology traversal, sections, offset/shell
#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRepAlgoAPI_Section.hxx>
#include <BRepOffsetAPI_MakeOffsetShape.hxx>
#include <BRepOffsetAPI_MakeThickSolid.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <GCPnts_UniformAbscissa.hxx>
#include <GCPnts_AbscissaPoint.hxx>
#include <GeomAPI_PointsToBSpline.hxx>


// ----------------------------------------------------------------
// Memory management configuration
// ----------------------------------------------------------------
// For environment variables
#ifdef _WIN32
#define SETENV(name, value) _putenv_s(name, value)
#else
#include <stdlib.h>
#define SETENV(name, value) setenv(name, value, 1)
#endif


struct OCCTConfigurator {
	OCCTConfigurator() {
		// 1. Enable Optimized Pool Allocator
		SETENV("MMGT_OPT", "1");

		// 2. Disable Zeroing (Performance)
		SETENV("MMGT_CLEAR", "0");

		// 3. Increase Small Block Pool limit to 256 (4 cache lines)
		SETENV("MMGT_CELLSIZE", "256");

		// 4. Increase Recycle Threshold to 64KB
		SETENV("MMGT_THRESHOLD", "65536");

		// 5. Keep MMGT_MMAP default (1)
	}
};

static OCCTConfigurator auto_config = {};

// ----------------------------------------------------------------
// Helper: Shape Handle Conversion
// ----------------------------------------------------------------
static inline Shape toShape(const TopoDS_Shape &s) {
	return new TopoDS_Shape(s);
}

static inline const TopoDS_Shape &fromShape(Shape s) {
	return *static_cast<const TopoDS_Shape *>(s);
}

// ----------------------------------------------------------------
// Cleanup (all returns)
// ----------------------------------------------------------------
void ccadcpp_free(Shape s) {
	if(s) {
		delete static_cast<TopoDS_Shape *>(s);
	}
}

// ----------------------------------------------------------------
// 2-D Primitives
// ----------------------------------------------------------------
Shape ccadcpp_circle(double cx, double cy, double radius) {
	try {
		// 1. Define the Axis (Position and Orientation)
		gp_Pnt center(cx, cy, 0.0);
		gp_Dir dir(0.0, 0.0, 1.0); // Z-up
		gp_Ax2 axis(center, dir);

		// 2. Create the Geometric Circle
		gp_Circ circle_geom(axis, radius);

		// 3. Build the Topological Edge
		BRepBuilderAPI_MakeEdge mkEdge(circle_geom);

		// Check if construction failed (optional but recommended)
		if(!mkEdge.IsDone()) {
			return nullptr;
		}

		TopoDS_Edge edge = mkEdge.Edge();

		// 4. Wrap in a Wire (to match your original intent)
		BRepBuilderAPI_MakeWire mkWire(edge);

		if(!mkWire.IsDone()) {
			return nullptr;
		}

		TopoDS_Wire w = mkWire.Wire();

		return toShape(w);
	} catch(...) { return nullptr; }
}

Shape ccadcpp_rectangle(double x1, double y1, double x2, double y2) {
	try {
		gp_Pnt p1(x1, y1, 0.0);
		gp_Pnt p2(x2, y1, 0.0);
		gp_Pnt p3(x2, y2, 0.0);
		gp_Pnt p4(x1, y2, 0.0);

		BRepBuilderAPI_MakeWire mkWire;
		mkWire.Add(BRepBuilderAPI_MakeEdge(p1, p2).Edge());
		mkWire.Add(BRepBuilderAPI_MakeEdge(p2, p3).Edge());
		mkWire.Add(BRepBuilderAPI_MakeEdge(p3, p4).Edge());
		mkWire.Add(BRepBuilderAPI_MakeEdge(p4, p1).Edge());

		return toShape(mkWire.Wire());
	} catch(...) { return nullptr; }
}

Shape ccadcpp_triangle(double x1, double y1, double x2, double y2, double x3, double y3) {
	try {
		gp_Pnt p1(x1, y1, 0), p2(x2, y2, 0), p3(x3, y3, 0);
		BRepBuilderAPI_MakeWire mkWire;
		mkWire.Add(BRepBuilderAPI_MakeEdge(p1, p2).Edge());
		mkWire.Add(BRepBuilderAPI_MakeEdge(p2, p3).Edge());
		mkWire.Add(BRepBuilderAPI_MakeEdge(p3, p1).Edge());
		return toShape(mkWire.Wire());
	} catch(...) { return nullptr; }
}

Shape ccadcpp_polygon(const double *pts, size_t npts) {
	if(npts < 3) {
		return nullptr;
	}
	try {
		BRepBuilderAPI_MakeWire mkWire;
		for(size_t i = 0; i < npts; ++i) {
			gp_Pnt p1(pts[2 * i], pts[2 * i + 1], 0.0);
			gp_Pnt p2(pts[2 * ((i + 1) % npts)], pts[2 * ((i + 1) % npts) + 1], 0.0);
			mkWire.Add(BRepBuilderAPI_MakeEdge(p1, p2).Edge());
		}
		return toShape(mkWire.Wire());
	} catch(...) { return nullptr; }
}

// ----------------------------------------------------------------
// 3-D Primitives
// ----------------------------------------------------------------
Shape ccadcpp_sphere(double cx, double cy, double cz, double radius) {
	try {
		gp_Pnt center(cx, cy, cz);
		return toShape(BRepPrimAPI_MakeSphere(center, radius).Shape());
	} catch(...) { return nullptr; }
}

Shape ccadcpp_box(double x1, double y1, double z1, double x2, double y2, double z2) {
	try {
		gp_Pnt p1(x1, y1, z1);
		gp_Pnt p2(x2, y2, z2);
		return toShape(BRepPrimAPI_MakeBox(p1, p2).Shape());
	} catch(...) { return nullptr; }
}

// ----------------------------------------------------------------
// Transformations
// ----------------------------------------------------------------
Shape ccadcpp_translate(Shape s, double dx, double dy, double dz) {
	if(!s) {
		return nullptr;
	}
	try {
		gp_Trsf trsf;
		trsf.SetTranslation(gp_Vec(dx, dy, dz));
		BRepBuilderAPI_Transform transf(fromShape(s), trsf);
		return toShape(transf.Shape());
	} catch(...) { return nullptr; }
}

Shape ccadcpp_rotate(Shape s, double ax, double ay, double az,
		      double ux, double uy, double uz, double angle) {
	if(!s) {
		return nullptr;
	}
	try {
		gp_Ax1 axis(gp_Pnt(ax, ay, az), gp_Dir(ux, uy, uz));
		gp_Trsf trsf;
		trsf.SetRotation(axis, angle);
		BRepBuilderAPI_Transform transf(fromShape(s), trsf);
		return toShape(transf.Shape());
	} catch(...) { return nullptr; }
}

Shape ccadcpp_transform(Shape s, const double mat[16]) {
	if(!s || !mat) {
		return nullptr;
	}
	try {
		gp_GTrsf gtrsf;

		// OCCT matrices are 1-based.
		// We map the input row-major 4x4 matrix to the Affine gp_GTrsf.
		// [ R  T ]
		// [ 0  1 ]

		// Row 1
		gtrsf.SetValue(1, 1, mat[0]);
		gtrsf.SetValue(1, 2, mat[1]);
		gtrsf.SetValue(1, 3, mat[2]);
		gtrsf.SetValue(1, 4, mat[3]); // Tx

		// Row 2
		gtrsf.SetValue(2, 1, mat[4]);
		gtrsf.SetValue(2, 2, mat[5]);
		gtrsf.SetValue(2, 3, mat[6]);
		gtrsf.SetValue(2, 4, mat[7]); // Ty

		// Row 3
		gtrsf.SetValue(3, 1, mat[8]);
		gtrsf.SetValue(3, 2, mat[9]);
		gtrsf.SetValue(3, 3, mat[10]);
		gtrsf.SetValue(3, 4, mat[11]); // Tz

		// BRepBuilderAPI_GTransform handles the heavy lifting.
		// It will convert analytic surfaces to BSplines if the matrix contains
		// shear or non-uniform scaling.
		// copy = Standard_True (safe default)
		BRepBuilderAPI_GTransform applier(fromShape(s), gtrsf, Standard_True);

		return toShape(applier.Shape());

	} catch(...) {
		return nullptr;
	}
}

Shape ccadcpp_scale(Shape s, double sx, double sy, double sz) {
	if(!s) {
		return nullptr;
	}
	try {
		// We use GTrsf (General Transform) because standard gp_Trsf
		// only supports Uniform scaling (sx=sy=sz).
		gp_GTrsf gtrsf;

		// Set diagonal elements for scaling along global axes
		gtrsf.SetValue(1, 1, sx);
		gtrsf.SetValue(2, 2, sy);
		gtrsf.SetValue(3, 3, sz);

		// Use GTransform to allow geometry deformation (e.g., Sphere -> Ellipsoid)
		BRepBuilderAPI_GTransform applier(fromShape(s), gtrsf, Standard_True);

		return toShape(applier.Shape());
	} catch(...) {
		return nullptr;
	}
}

Shape ccadcpp_mirror(Shape s, double ax, double ay, double az,
		      double ux, double uy, double uz) {
	if(!s) {
		return nullptr;
	}
	try {
		gp_Pnt p(ax, ay, az);
		gp_Dir d(ux, uy, uz);
		gp_Ax2 plane(p, d); // Defines a coordinate system (Main Axis = Normal)

		gp_Trsf trsf;
		trsf.SetMirror(plane); // Mirror across the XY plane of the given axis

		// Standard Transform is sufficient (Mirror is a rigid body transform)
		BRepBuilderAPI_Transform applier(fromShape(s), trsf);

		return toShape(applier.Shape());
	} catch(...) { return nullptr; }
}

// ----------------------------------------------------------------
// Operations: Extrude, Sweep, Revolve, Loft
// ----------------------------------------------------------------
Shape ccadcpp_extrude(Shape shape2d, double ux, double uy, double uz) {
	if(!shape2d) {
		return nullptr;
	}
	try {
		const TopoDS_Shape &w = fromShape(shape2d);
		TopoDS_Face f;

		if(w.ShapeType() == TopAbs_FACE) {
			f = TopoDS::Face(w);
		} else if(w.ShapeType() == TopAbs_WIRE) {
			// BRepBuilderAPI_MakeFace assumes wire is planar
			f = BRepBuilderAPI_MakeFace(TopoDS::Wire(w)).Face();
		} else {
			return nullptr;
		}

		gp_Vec dir(ux, uy, uz);
		return toShape(BRepPrimAPI_MakePrism(f, dir).Shape());
	} catch(...) { return nullptr; }
}

//// Sweep a profile along an arbitrary path shape
//  profile : the cross-section to sweep (must be a valid shape)
//  path    : the spine of the sweep - must be a wire or a shape that can be
//            interpreted as a wire (e.g. a single edge or a collection of
//            edges).  If the input is not a wire, we try to build one from its
//            edges.  On failure the function returns nullptr.
//
//  Returns the swept solid or nullptr on error.
//
Shape ccadcpp_sweep(Shape profile, Shape path) {
	// --- 1. Basic sanity check ------------------------------------------------
	if(!profile || !path) {
		return nullptr;
	}

	try {
		// --- 2. Convert the user-supplied path into a TopoDS_Wire ----------------
		TopoDS_Shape rawPath = fromShape(path); // generic shape
		TopoDS_Wire pathWire;

		if(rawPath.ShapeType() == TopAbs_WIRE) {
			// Path is already a wire - cast it directly
			pathWire = TopoDS::Wire(rawPath);
		} else {
			// Look for a wire nested inside the shape
			TopExp_Explorer expW(rawPath, TopAbs_WIRE);
			if(expW.More()) {
				pathWire = TopoDS::Wire(expW.Current());
			} else {
				// No wire - try to build one from all edges in the shape
				BRepBuilderAPI_MakeWire mkWire;
				for(TopExp_Explorer expE(rawPath, TopAbs_EDGE); expE.More(); expE.Next()) {
					mkWire.Add(TopoDS::Edge(expE.Current()));
				}

				if(!mkWire.IsDone() || mkWire.Wire().IsNull()) {
					return nullptr; // cannot form a valid spine
				}

				pathWire = mkWire.Wire();
			}
		}

		// --- 3. Build the pipe shell -------------------------------------------
		BRepOffsetAPI_MakePipeShell pipe(pathWire);
		pipe.Add(fromShape(profile)); // cross-section profile

		pipe.Build();
		if(!pipe.IsDone()) {
			return nullptr;
		}

		// --- 4. Return the resulting solid -------------------------------------
		return toShape(pipe.Shape());
	} catch(...) {
		return nullptr;
	}
}

Shape ccadcpp_revolve(Shape s, double ax, double ay, double az,
		       double ux, double uy, double uz, double angle) {
	if(!s) {
		return nullptr;
	}
	try {
		gp_Pnt p(ax, ay, az);
		gp_Dir d(ux, uy, uz);
		gp_Ax1 axis(p, d);
		BRepPrimAPI_MakeRevol revol(fromShape(s), axis, angle);
		return toShape(revol.Shape());
	} catch(...) { return nullptr; }
}


// ----------------------------------------------------------------
// Loft Implementation
// ----------------------------------------------------------------

//// Main loft routine
// Use BRepFill_CompatibleWires. This OCCT tool automatically
// cuts edges (e.g., splits a circle into 4 arcs) to match the topology
// of the target shape (e.g., a square) while preserving sharp vertices.
Shape ccadcpp_loft(const Shape *shapes,
		    size_t n,
		    bool solid,
		    bool ruled) {
	if(!shapes || n < 2) {
		return nullptr;
	}

	try {
		// 1. Collect input Wiree
		TopTools_SequenceOfShape inputWires;

		for(size_t i = 0; i < n; ++i) {
			TopoDS_Shape s = fromShape(shapes[i]);
			if(s.IsNull()) {
				return nullptr;
			}

			// Extract the Wire from the Shape
			if(s.ShapeType() != TopAbs_WIRE) {
				TopExp_Explorer exp(s, TopAbs_WIRE);
				if(exp.More()) {
					s = exp.Current();
				} else {
					// If no wire found (e.g. passing an Edge), try to make one
					TopExp_Explorer expE(s, TopAbs_EDGE);
					if(expE.More()) {
						BRepBuilderAPI_MakeWire mkWire;
						mkWire.Add(TopoDS::Edge(expE.Current()));
						s = mkWire.Wire();
					} else {
						return nullptr; // Invalid input
					}
				}
			}
			inputWires.Append(TopoDS::Wire(s));
		}

		// 2. Make Wires Compatible
		//   This logic aligns the wires and splits edges so that a Circle (1 edge)
		//   can loft to a Square (4 edges) without smoothing the Square's corne//
		BRepFill_CompatibleWires fixer(inputWires);
		fixer.SetPercent(0.1); // Precision for matching vertices
		fixer.Perform();

		TopTools_SequenceOfShape correctedWires;
		bool compatibilityMode = Standard_True;

		if(fixer.IsDone()) {
			// Use the processed wires (Circle is now split into arcs)
			correctedWires = fixer.Shape();
		} else {
			// Fallback: Use original wires if compatibility alg fails.
			// We disable compatibility check in ThruSections so it doesn't crash,
			// though the mesh might be twisted.
			correctedWires = inputWires;
			compatibilityMode = Standard_False;
		}

		// 3. Build the Loft
		// Param 3 (1e-6) is precision
		BRepOffsetAPI_ThruSections generator(solid, ruled, 1e-6);

		// If wires were successfully made compatible, we turn on the check.
		// This creates a cleaner mesh. If not, we turn it off to force creation.
		generator.CheckCompatibility(compatibilityMode);

		for(int i = 1; i <= correctedWires.Length(); i++) {
			generator.AddWire(TopoDS::Wire(correctedWires.Value(i)));
		}

		generator.Build();
		if(!generator.IsDone()) {
			return nullptr;
		}

		TopoDS_Shape result = generator.Shape();

		// 4. Fix Solid topology if requested
		if(solid && result.ShapeType() == TopAbs_SOLID) {
			ShapeFix_Solid fix;
			fix.Init(TopoDS::Solid(result));
			fix.Perform();
			result = fix.Solid();
		}

		return toShape(result);

	} catch(...) {
		return nullptr;
	}
}

// ----------------------------------------------------------------
// Booleans
// ----------------------------------------------------------------
Shape ccadcpp_union(Shape a, Shape b) {
	if(!a || !b) {
		return nullptr;
	}
	try {
		return toShape(BRepAlgoAPI_Fuse(fromShape(a), fromShape(b)).Shape());
	} catch(...) { return nullptr; }
}

Shape ccadcpp_difference(Shape a, Shape b) {
	if(!a || !b) {
		return nullptr;
	}
	try {
		return toShape(BRepAlgoAPI_Cut(fromShape(a), fromShape(b)).Shape());
	} catch(...) { return nullptr; }
}

Shape ccadcpp_intersection(Shape a, Shape b) {
	if(!a || !b) {
		return nullptr;
	}
	try {
		return toShape(BRepAlgoAPI_Common(fromShape(a), fromShape(b)).Shape());
	} catch(...) { return nullptr; }
}

// ----------------------------------------------------------------
// Splines & Advanced
// ----------------------------------------------------------------


//// Create a wire from 3-node quadratic segments (FEM style).
//
// The array is interpreted as:
// Segment 1: P[0] (Start), P[1] (Mid), P[2] (End)
// Segment 2: P[2] (Start), P[3] (Mid), P[4] (End)
// ...
//
// pts  : Flat array of coords {x0,y0,z0, x1,y1,z1...}
// npts : Total points. Must be odd (2*N_segments + 1).
//        E.g., 3 points for 1 segment, 5 points for 2 segments.
//  Example:
//  double nodes[] = {
//      0.0, 0.0, 0.0,   // Start
//      0.5, 0.2, 0.0,   // Mid 1 (Curve goes through here)
//      1.0, 0.0, 0.0,   // End 1 / Start 2
//      1.5, -0.2, 0.0,  // Mid 2 (Curve goes through here)
//      2.0, 0.0, 0.0    // End 2
//  };
//  // 5 points = 2 segments
//  Shape fem_wire = occt_quadratic_spline_wire(nodes, 5);
// -----------------------------------------------------------------
Shape ccadcpp_quadratic_spline_wire(const double *pts, size_t npts) {
	// We need at least 3 points (1 segment) and an odd number of points
	// to maintain the Start-Mid-End chain continuity.
	if(!pts || npts < 3 || (npts % 2 == 0)) {
		return nullptr;
	}

	try {
		BRepBuilderAPI_MakeWire mkWire;

		// We construct a Quadratic B-Spline:
		// A degree 2 curve through 3 points P0, P1, P2 is defined.
		//
		// To do this explicitly in OCCT without an approximator:
		// We calculate the geometric "Poles" (Control Points) required to make
		// the curve pass through the Mid point.
		//
		// For a rational B-Spline passing through P0(t=0), P1(t=0.5), P2(t=1):
		// The middle Control Pole (C1) is NOT P1.
		// C1 = 2*P1 - 0.5*P0 - 0.5*P2

		for(size_t i = 0; i < npts - 2; i += 2) {
			gp_Pnt P0(pts[3 * i], pts[3 * i + 1], pts[3 * i + 2]);
			gp_Pnt Pmid(pts[3 * (i + 1)], pts[3 * (i + 1) + 1], pts[3 * (i + 1) + 2]);
			gp_Pnt P2(pts[3 * (i + 2)], pts[3 * (i + 2) + 1], pts[3 * (i + 2) + 2]);

			gp_Pnt C1;
			C1.SetX(2.0 * Pmid.X() - 0.5 * P0.X() - 0.5 * P2.X());
			C1.SetY(2.0 * Pmid.Y() - 0.5 * P0.Y() - 0.5 * P2.Y());
			C1.SetZ(2.0 * Pmid.Z() - 0.5 * P0.Z() - 0.5 * P2.Z());

			TColgp_Array1OfPnt poles(1, 3);
			poles(1) = P0;
			poles(2) = C1;
			poles(3) = P2;

			TColStd_Array1OfReal knots(1, 2);
			knots(1) = 0.0;
			knots(2) = 1.0;

			TColStd_Array1OfInteger mults(1, 2);
			mults(1) = 3;
			mults(2) = 3;

			Handle(Geom_Curve) curve = new Geom_BSplineCurve(poles, knots, mults, 2);

			TopoDS_Edge edge = BRepBuilderAPI_MakeEdge(curve).Edge();
			mkWire.Add(edge);
		}

		if(!mkWire.IsDone()) {
			return nullptr;
		}
		return toShape(mkWire.Wire());

	} catch(...) {
		return nullptr;
	}
}

Shape ccadcpp_face_from_wire(Shape wire) {
	if(!wire) {
		return nullptr;
	}
	try {
		return toShape(BRepBuilderAPI_MakeFace(TopoDS::Wire(fromShape(wire))).Face());
	} catch(...) { return nullptr; }
}


// ----------------------------------------------------------------
// Shape Cleanup
// ----------------------------------------------------------------

// HELPER: Validate Shape Validity
// Returns true only if OCCT thinks the geometry is mathematically sound
bool IsShapeValid(const TopoDS_Shape &s) {
	if(s.IsNull()) {
		return false;
	}
	BRepCheck_Analyzer checker(s);
	return checker.IsValid();
}

// HELPER: Check if Wire is Safe to Cap
bool IsWireSafe(const TopoDS_Wire &w) {
	if(w.IsNull()) {
		return false;
	}

	// 1. Check basic topology validity
	if(!IsShapeValid(w)) {
		return false;
	}

	// 2. Check for Self-Intersection (Major cause of crashes)
	// We need a face to run ShapeAnalysis_Wire, so we make a dummy plane or use null
	Handle(ShapeAnalysis_Wire) analyzer = new ShapeAnalysis_Wire();
	analyzer->Load(w);
	analyzer->CheckSelfIntersection();
	if(analyzer->StatusSelfIntersection(ShapeExtend_FAIL)) {
		return false;
	}

	return true;
}

// HELPER: Fill Hole
TopoDS_Shape FillHole(const TopoDS_Wire &wire) {
	// 1. Sanity Check
	if(!IsWireSafe(wire)) {
		return TopoDS_Shape();
	}

	TopoDS_Shape resultFace;

	try {
		// 2. Try Planar Cap (Fastest, Safest)
		BRepBuilderAPI_FindPlane planeFinder(wire, 1.0e-3);
		if(planeFinder.Found()) {
			BRepBuilderAPI_MakeFace mkFace(planeFinder.Plane(), wire);
			if(mkFace.IsDone()) {
				resultFace = mkFace.Face();
			}
		}

		// 3. Try Ruled Cap (Tent) if Planar failed
		if(resultFace.IsNull()) {
			// Calculate Centroid
			GProp_GProps props;
			BRepGProp::LinearProperties(wire, props);
			gp_Pnt centroid = props.CentreOfMass();
			TopoDS_Vertex vCenter = BRepBuilderAPI_MakeVertex(centroid).Vertex();

			// Loft Wire -> Center
			BRepOffsetAPI_ThruSections lofter(Standard_False, Standard_True, 1.0e-3);
			lofter.AddWire(wire);
			lofter.AddVertex(vCenter);
			lofter.Build();

			if(lofter.IsDone()) {
				resultFace = lofter.Shape();
			}
		}

		// 4. Validate the Result
		// Never return a broken face, it will crash the Sewer or Unifier later
		if(!resultFace.IsNull()) {
			if(IsShapeValid(resultFace)) {
				return resultFace;
			}
		}
	} catch(...) {
		return TopoDS_Shape();
	}

	return TopoDS_Shape();
}

//// Simplify to Solid: fill holes and return solid
Shape ccadcpp_simplify_to_solid(const Shape s) {
	if(!s) {
		return nullptr;
	}

	TopoDS_Shape resultShape;

	try {
		TopoDS_Shape input = fromShape(s);

		// 1. PRE-FIX: Aggressive Topology Repair
		ShapeFix_Shape preFixer(input);
		preFixer.SetPrecision(1.0e-4);
		preFixer.SetMaxTolerance(1.0e-2);
		preFixer.Perform();
		input = preFixer.Shape();

		// 2. SEWING
		BRepBuilderAPI_Sewing sewer(1.0e-3);
		sewer.Add(input);
		sewer.Perform();
		TopoDS_Shape sewedShape = sewer.SewedShape();

		// 3. HOLE FILLING
		ShapeAnalysis_FreeBounds freeBounds(sewedShape, 1.0e-3);
		const TopoDS_Compound &closedWires = freeBounds.GetClosedWires();

		bool capsAdded = false;
		TopExp_Explorer wireExp(closedWires, TopAbs_WIRE);

		while(wireExp.More()) {
			TopoDS_Wire wire = TopoDS::Wire(wireExp.Current());

			// Defensive Cap
			TopoDS_Shape cap = FillHole(wire);
			if(!cap.IsNull()) {
				sewer.Add(cap);
				capsAdded = true;
			}
			wireExp.Next();
		}

		// 4. RE-SEW
		if(capsAdded) {
			sewer.Perform();
			sewedShape = sewer.SewedShape();
		}

		// 5. MAKE SOLID
		TopoDS_Compound resultComp;
		BRep_Builder b;
		b.MakeCompound(resultComp);

		TopExp_Explorer shellExp(sewedShape, TopAbs_SHELL);
		bool foundAny = false;

		while(shellExp.More()) {
			TopoDS_Shell sh = TopoDS::Shell(shellExp.Current());
			BRepBuilderAPI_MakeSolid mkSolid(sh);

			if(mkSolid.IsDone()) {
				TopoDS_Solid rawSolid = mkSolid.Solid();

				// Fix orientation (Make sure volume is positive)
				ShapeFix_Solid solidFixer(rawSolid);
				solidFixer.Perform();

				b.Add(resultComp, solidFixer.Solid());
				foundAny = true;
			}
			shellExp.Next();
		}

		if(!foundAny) {
			resultShape = sewedShape; // Fallback to shell
		} else {
			resultShape = resultComp;
		}

		// 6. SIMPLIFY
		try {
			// Pre-check validity before passing to Unifier
			if(IsShapeValid(resultShape)) {
				ShapeUpgrade_UnifySameDomain unifier(resultShape, Standard_True, Standard_True, Standard_False);
				unifier.AllowInternalEdges(Standard_True);
				unifier.Build();
				return toShape(unifier.Shape());
			} else {
				// If shape is invalid, UnifySameDomain WILL crash. Return un-simplified.
				return toShape(resultShape);
			}
		} catch(...) {
			return toShape(resultShape);
		}

	} catch(Standard_Failure const &) {
		return nullptr;
	} catch(...) {
		return nullptr;
	}
}

//// Simplify: basic unify
Shape ccadcpp_simplify(const Shape s) {
	// return s;
	// OSD::SetSignal(Standard_True);
	if(!s) {
		return nullptr;
	}

	try {
		TopoDS_Shape shape = fromShape(s);

		// 1. Fix
		ShapeFix_Shape fixer(shape);
		fixer.Perform();
		shape = fixer.Shape();

		// 2. Validate
		if(!IsShapeValid(shape)) {
			return s;
		}

		// 3. Unify
		ShapeUpgrade_UnifySameDomain unifier(shape, Standard_True, Standard_True, Standard_False);
		unifier.AllowInternalEdges(Standard_True);
		unifier.Build();
		return toShape(unifier.Shape());
		return toShape(shape);

	} catch(...) {
		return s;
	}
}

// ----------------------------------------------------------------
// Validation
// ----------------------------------------------------------------
int ccadcpp_is_valid(Shape s) {
	if(!s) return 0;
	try {
		const TopoDS_Shape &shape = fromShape(s);
		if(shape.IsNull()) return 0;
		BRepCheck_Analyzer checker(shape);
		return checker.IsValid() ? 1 : 0;
	} catch(...) {
		return 0;
	}
}

// ----------------------------------------------------------------
// Robust Shape Repair (ccad_heal)
// Multi-pass repair pipeline that handles:
//   - Degenerate edges/wires
//   - Gap closing (sewing with tolerance)
//   - Face orientation fixing
//   - Tolerance harmonization
//   - Hole filling (planar + ruled caps)
//   - Shell → solid promotion
//   - Self-intersection avoidance
// ----------------------------------------------------------------

// Debug print macro - uncomment to enable repair diagnostics
// #define HEAL_DEBUG
#ifdef HEAL_DEBUG
#define HEAL_LOG(fmt, ...) fprintf(stderr, "  [heal] " fmt "\n", ##__VA_ARGS__)
#else
#define HEAL_LOG(fmt, ...) ((void)0)
#endif

static int CountShapeType(const TopoDS_Shape &s, TopAbs_ShapeEnum type) {
	int count = 0;
	for(TopExp_Explorer ex(s, type); ex.More(); ex.Next()) count++;
	return count;
}

Shape ccadcpp_heal(Shape s) {
	if(!s) return nullptr;

	try {
		TopoDS_Shape shape = fromShape(s);
		if(shape.IsNull()) return nullptr;

		// Check if already a valid solid - fast path
		{
			BRepCheck_Analyzer checker(shape);
			if(checker.IsValid()) {
				bool hasSolid = false;
				for(TopExp_Explorer ex(shape, TopAbs_SOLID); ex.More(); ex.Next()) {
					hasSolid = true;
					break;
				}
				if(hasSolid) {
					HEAL_LOG("pass 0: already valid solid, fast path");
					return toShape(shape);
				}
			}
		}

		HEAL_LOG("input: %d faces, %d edges, %d vertices, type=%d",
			CountShapeType(shape, TopAbs_FACE),
			CountShapeType(shape, TopAbs_EDGE),
			CountShapeType(shape, TopAbs_VERTEX),
			(int)shape.ShapeType());

		// ---- Pass 1: Fix wireframe (remove small edges, fix gaps) ----
		HEAL_LOG("pass 1: wireframe fix");
		try {
			ShapeFix_Wireframe wfFixer(shape);
			wfFixer.SetPrecision(1.0e-4);
			wfFixer.FixSmallEdges();
			wfFixer.FixWireGaps();
			shape = wfFixer.Shape();
			HEAL_LOG("  wireframe fix done: %d faces", CountShapeType(shape, TopAbs_FACE));
		} catch(...) {
			HEAL_LOG("  wireframe fix failed, continuing");
		}

		// ---- Pass 2: General shape fix (wires, faces, shells) ----
		HEAL_LOG("pass 2: ShapeFix_Shape");
		try {
			ShapeFix_Shape fixer(shape);
			fixer.SetPrecision(1.0e-4);
			fixer.SetMaxTolerance(1.0e-2);
			fixer.SetMinTolerance(1.0e-7);
			fixer.FixWireTool()->FixReorderMode() = 1;
			fixer.FixWireTool()->FixConnectedMode() = 1;
			fixer.FixWireTool()->ClosedWireMode() = 1;
			fixer.FixWireTool()->FixDegeneratedMode() = 1;
			fixer.FixWireTool()->FixSelfIntersectionMode() = 1;
			fixer.FixFaceTool()->FixOrientationMode() = 1;
			fixer.FixFaceTool()->FixWireMode() = 1;
			fixer.FixShellTool()->FixOrientationMode() = 1;
			fixer.Perform();
			shape = fixer.Shape();
			HEAL_LOG("  shape fix done: %d faces", CountShapeType(shape, TopAbs_FACE));
		} catch(...) {
			HEAL_LOG("  ShapeFix_Shape failed, continuing");
		}

		// ---- Pass 3: Sewing (close gaps between faces) ----
		HEAL_LOG("pass 3: sewing");
		TopoDS_Shape sewedShape = shape;
		try {
			BRepBuilderAPI_Sewing sewer(1.0e-3);
			sewer.SetNonManifoldMode(false);
			sewer.SetFloatingEdgesMode(true);
			sewer.Add(shape);
			sewer.Perform();
			sewedShape = sewer.SewedShape();
			HEAL_LOG("  sewing done: %d faces, %d shells",
				CountShapeType(sewedShape, TopAbs_FACE),
				CountShapeType(sewedShape, TopAbs_SHELL));
		} catch(...) {
			HEAL_LOG("  sewing failed, using pre-sew shape");
			sewedShape = shape;
		}

		// ---- Pass 4: Hole filling ----
		HEAL_LOG("pass 4: hole filling");
		bool capsAdded = false;
		BRepBuilderAPI_Sewing holeSewer(1.0e-3);
		holeSewer.Add(sewedShape);

		try {
			ShapeAnalysis_FreeBounds freeBounds(sewedShape, 1.0e-3);
			const TopoDS_Compound &closedWires = freeBounds.GetClosedWires();
			int holeCount = 0;

			for(TopExp_Explorer wireExp(closedWires, TopAbs_WIRE); wireExp.More(); wireExp.Next()) {
				TopoDS_Wire wire = TopoDS::Wire(wireExp.Current());
				holeCount++;

				if(!IsWireSafe(wire)) {
					HEAL_LOG("  hole %d: wire not safe, skipping", holeCount);
					continue;
				}

				// Try planar cap first
				TopoDS_Shape cap;
				try {
					BRepBuilderAPI_FindPlane planeFinder(wire, 1.0e-3);
					if(planeFinder.Found()) {
						BRepBuilderAPI_MakeFace mkFace(planeFinder.Plane(), wire);
						if(mkFace.IsDone() && IsShapeValid(mkFace.Face())) {
							cap = mkFace.Face();
							HEAL_LOG("  hole %d: planar cap", holeCount);
						}
					}
				} catch(...) {}

				// Fallback: ruled cap (loft wire to centroid)
				if(cap.IsNull()) {
					try {
						GProp_GProps props;
						BRepGProp::LinearProperties(wire, props);
						gp_Pnt centroid = props.CentreOfMass();
						TopoDS_Vertex vCenter = BRepBuilderAPI_MakeVertex(centroid).Vertex();

						BRepOffsetAPI_ThruSections lofter(false, true, 1.0e-3);
						lofter.AddWire(wire);
						lofter.AddVertex(vCenter);
						lofter.Build();
						if(lofter.IsDone()) {
							TopoDS_Shape loftResult = lofter.Shape();
							if(!loftResult.IsNull() && IsShapeValid(loftResult)) {
								cap = loftResult;
								HEAL_LOG("  hole %d: ruled cap", holeCount);
							}
						}
					} catch(...) {
						HEAL_LOG("  hole %d: cap failed", holeCount);
					}
				}

				if(!cap.IsNull()) {
					holeSewer.Add(cap);
					capsAdded = true;
				}
			}
			HEAL_LOG("  found %d holes, capped %s", holeCount,
				capsAdded ? "some" : "none");
		} catch(...) {
			HEAL_LOG("  hole analysis failed");
		}

		// Re-sew if caps were added
		if(capsAdded) {
			try {
				holeSewer.Perform();
				sewedShape = holeSewer.SewedShape();
				HEAL_LOG("  re-sew after capping: %d faces",
					CountShapeType(sewedShape, TopAbs_FACE));
			} catch(...) {
				HEAL_LOG("  re-sew failed");
			}
		}

		// ---- Pass 5: Shell → Solid promotion ----
		HEAL_LOG("pass 5: make solid");
		TopoDS_Shape resultShape = sewedShape;

		{
			TopoDS_Compound resultComp;
			BRep_Builder builder;
			builder.MakeCompound(resultComp);
			bool foundSolid = false;

			// First check if we already have solids
			for(TopExp_Explorer ex(sewedShape, TopAbs_SOLID); ex.More(); ex.Next()) {
				builder.Add(resultComp, ex.Current());
				foundSolid = true;
			}

			if(!foundSolid) {
				// Promote shells to solids
				for(TopExp_Explorer shellExp(sewedShape, TopAbs_SHELL); shellExp.More(); shellExp.Next()) {
					TopoDS_Shell sh = TopoDS::Shell(shellExp.Current());
					try {
						// Fix shell orientation first
						ShapeFix_Shell shellFixer(sh);
						shellFixer.Perform();
						sh = shellFixer.Shell();

						BRepBuilderAPI_MakeSolid mkSolid(sh);
						if(mkSolid.IsDone()) {
							TopoDS_Solid rawSolid = mkSolid.Solid();

							// Fix solid orientation (ensure positive volume)
							ShapeFix_Solid solidFixer(rawSolid);
							solidFixer.Perform();
							TopoDS_Shape fixedShape = solidFixer.Solid();
							TopoDS_Solid fixedSolid = TopoDS::Solid(fixedShape);

							// Verify volume is positive
							GProp_GProps gprops;
							BRepGProp::VolumeProperties(fixedSolid, gprops);
							if(gprops.Mass() > 0) {
								builder.Add(resultComp, fixedSolid);
								foundSolid = true;
								HEAL_LOG("  promoted shell to solid (vol=%.4f)", gprops.Mass());
							} else {
								HEAL_LOG("  shell produced negative volume, reversing");
								fixedSolid.Reverse();
								GProp_GProps gprops2;
								BRepGProp::VolumeProperties(fixedSolid, gprops2);
								if(gprops2.Mass() > 0) {
									builder.Add(resultComp, fixedSolid);
									foundSolid = true;
								}
							}
						}
					} catch(...) {
						HEAL_LOG("  shell→solid promotion failed for one shell");
					}
				}
			}

			if(foundSolid) {
				// If only one solid, unwrap from compound
				int solidCount = CountShapeType(resultComp, TopAbs_SOLID);
				if(solidCount == 1) {
					TopExp_Explorer ex(resultComp, TopAbs_SOLID);
					resultShape = ex.Current();
				} else {
					resultShape = resultComp;
				}
				HEAL_LOG("  result: %d solid(s)", solidCount);
			} else {
				HEAL_LOG("  no solids produced, returning sewn shape");
				resultShape = sewedShape;
			}
		}

		// ---- Pass 6: Final fix + unify same-domain faces ----
		HEAL_LOG("pass 6: final fix + unify");
		try {
			ShapeFix_Shape finalFixer(resultShape);
			finalFixer.SetPrecision(1.0e-4);
			finalFixer.Perform();
			resultShape = finalFixer.Shape();
		} catch(...) {
			HEAL_LOG("  final fix failed");
		}

		try {
			BRepCheck_Analyzer preCheck(resultShape);
			if(preCheck.IsValid()) {
				ShapeUpgrade_UnifySameDomain unifier(resultShape, true, true, false);
				unifier.AllowInternalEdges(true);
				unifier.Build();
				resultShape = unifier.Shape();
				HEAL_LOG("  unified same-domain faces");
			} else {
				HEAL_LOG("  skipping unify (shape not valid for unifier)");
			}
		} catch(...) {
			HEAL_LOG("  unify failed, using pre-unify result");
		}

		// ---- Final validation ----
		{
			BRepCheck_Analyzer finalCheck(resultShape);
			HEAL_LOG("final: valid=%s, %d faces, %d edges, type=%d",
				finalCheck.IsValid() ? "yes" : "no",
				CountShapeType(resultShape, TopAbs_FACE),
				CountShapeType(resultShape, TopAbs_EDGE),
				(int)resultShape.ShapeType());
		}

		return toShape(resultShape);

	} catch(Standard_Failure const &e) {
		HEAL_LOG("OCCT exception: %s", e.GetMessageString());
		return nullptr;
	} catch(...) {
		HEAL_LOG("unknown exception");
		return nullptr;
	}
}

// ----------------------------------------------------------------
// Analysis
// ----------------------------------------------------------------
int ccadcpp_bounding_sphere(Shape s, double *x, double *y, double *z, double *r) {
	if(!s || !x || !y || !z || !r) {
		return -1;
	}
	try {
		// 1. Compute Axis Aligned Bounding Box (AABB)
		Bnd_Box box;
		// Use triangulation if available, otherwise geometry controls
		// true = use triangulation (more precise if meshed), false = geometry
		BRepBndLib::Add(fromShape(s), box, false);

		if(box.IsVoid()) {
			return -1;
		}

		// 2. Get Min/Max
		double xmin, ymin, zmin, xmax, ymax, zmax;
		box.Get(xmin, ymin, zmin, xmax, ymax, zmax);

		// 3. Compute Center
		*x = (xmin + xmax) * 0.5;
		*y = (ymin + ymax) * 0.5;
		*z = (zmin + zmax) * 0.5;

		// 4. Compute Radius (Half Diagonal)
		// This is a "loose" bounding sphere. Minimal enclosing sphere
		// is harder to compute, but this covers the object safely.
		double dx = xmax - xmin;
		double dy = ymax - ymin;
		double dz = zmax - zmin;

		*r = 0.5 * std::sqrt(dx * dx + dy * dy + dz * dz);

		return 0;
	} catch(...) { return -1; }
}

// Mesh-based volume via divergence theorem: V = (1/6) * Σ v0 · (v1 × v2)
static double MeshVolume(const TopoDS_Shape &shape) {
	double vol = 0.0;
	for(TopExp_Explorer faceExp(shape, TopAbs_FACE); faceExp.More(); faceExp.Next()) {
		const TopoDS_Face &face = TopoDS::Face(faceExp.Current());
		TopLoc_Location loc;
		Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, loc);
		if(tri.IsNull()) continue;

		gp_Trsf trsf = loc.IsIdentity() ? gp_Trsf() : loc.Transformation();
		bool reversed = (face.Orientation() == TopAbs_REVERSED);

		for(int i = 1; i <= tri->NbTriangles(); i++) {
			int n1, n2, n3;
			tri->Triangle(i).Get(n1, n2, n3);
			if(reversed) std::swap(n2, n3);

			gp_Pnt p0 = tri->Node(n1).Transformed(trsf);
			gp_Pnt p1 = tri->Node(n2).Transformed(trsf);
			gp_Pnt p2 = tri->Node(n3).Transformed(trsf);

			// Signed volume of tetrahedron formed with origin
			vol += p0.X() * (p1.Y()*p2.Z() - p2.Y()*p1.Z())
			     + p1.X() * (p2.Y()*p0.Z() - p0.Y()*p2.Z())
			     + p2.X() * (p0.Y()*p1.Z() - p1.Y()*p0.Z());
		}
	}
	return fabs(vol) / 6.0;
}

// Mesh-based surface area: Σ 0.5 * ||(v1-v0) × (v2-v0)||
static double MeshArea(const TopoDS_Shape &shape) {
	double area = 0.0;
	for(TopExp_Explorer faceExp(shape, TopAbs_FACE); faceExp.More(); faceExp.Next()) {
		const TopoDS_Face &face = TopoDS::Face(faceExp.Current());
		TopLoc_Location loc;
		Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, loc);
		if(tri.IsNull()) continue;

		gp_Trsf trsf = loc.IsIdentity() ? gp_Trsf() : loc.Transformation();

		for(int i = 1; i <= tri->NbTriangles(); i++) {
			int n1, n2, n3;
			tri->Triangle(i).Get(n1, n2, n3);

			gp_Pnt p0 = tri->Node(n1).Transformed(trsf);
			gp_Pnt p1 = tri->Node(n2).Transformed(trsf);
			gp_Pnt p2 = tri->Node(n3).Transformed(trsf);

			gp_Vec v1(p0, p1), v2(p0, p2);
			area += 0.5 * v1.Crossed(v2).Magnitude();
		}
	}
	return area;
}

// Check if a shape has real geometry or is mesh-only
static bool IsMeshOnly(const TopoDS_Shape &shape) {
	for(TopExp_Explorer ex(shape, TopAbs_FACE); ex.More(); ex.Next()) {
		const TopoDS_Face &face = TopoDS::Face(ex.Current());
		Handle(Geom_Surface) surf = BRep_Tool::Surface(face);
		if(!surf.IsNull()) return false; // has real geometry
	}
	return true;
}

double ccadcpp_volume(Shape s) {
	if(!s) {
		return 0.0;
	}
	try {
		const TopoDS_Shape &shape = fromShape(s);
		if(IsMeshOnly(shape)) {
			return MeshVolume(shape);
		}
		GProp_GProps props;
		BRepGProp::VolumeProperties(shape, props);
		return props.Mass();
	} catch(...) { return 0.0; }
}

double ccadcpp_surface_area(Shape s) {
	if(!s) {
		return 0.0;
	}
	try {
		const TopoDS_Shape &shape = fromShape(s);
		if(IsMeshOnly(shape)) {
			return MeshArea(shape);
		}
		GProp_GProps props;
		BRepGProp::SurfaceProperties(shape, props);
		return props.Mass();
	} catch(...) { return 0.0; }
}

int ccadcpp_centroid(Shape s, double *cx, double *cy, double *cz) {
	if(!s || !cx || !cy || !cz) {
		return -1;
	}
	try {
		const TopoDS_Shape &shape = fromShape(s);
		GProp_GProps props;

		// Determine best property type based on shape dimension
		// 1. Try Volume (Solid)
		BRepGProp::VolumeProperties(shape, props);

		// If volume is negligible (e.g. it's a Face or Wire), try Surface
		if(props.Mass() < Precision::Confusion()) {
			BRepGProp::SurfaceProperties(shape, props);
		}

		// If Area is negligible (e.g. it's a Wire/Edge), try Linear
		if(props.Mass() < Precision::Confusion()) {
			BRepGProp::LinearProperties(shape, props);
		}

		// If still zero, we can't compute a centroid
		if(props.Mass() < Precision::Confusion()) {
			return -1;
		}

		gp_Pnt center = props.CentreOfMass();
		*cx = center.X();
		*cy = center.Y();
		*cz = center.Z();

		return 0;
	} catch(...) { return -1; }
}

int ccadcpp_inertia(Shape s, double density,
		     double *Ixx, double *Iyy, double *Izz) {
	if(!s || !Ixx || !Iyy || !Izz) {
		return -1;
	}
	try {
		GProp_GProps props;

		// We assume the user wants Inertia of a SOLID volume.
		// (Using VolumeProperties calculates geometric inertia based on Volume)
		BRepGProp::VolumeProperties(fromShape(s), props);

		// Get the Matrix of Inertia relative to the GLOBAL Origin.
		// Note: This is the geometric inertia (integral of position^2 * dV).
		gp_Mat matrix = props.MatrixOfInertia();

		// Extract diagonal elements (Moments about global X, Y, Z)
		// Scale by density (Mass = Volume * Density)
		*Ixx = matrix(1, 1) * density;
		*Iyy = matrix(2, 2) * density;
		*Izz = matrix(3, 3) * density;

		return 0;
	} catch(...) {
		return -1;
	}
}

// Enumerator
// 0 = Edge, 1 = Wire, 2 = Face, 3 = Solid, 4 = Other
int ccadcpp_shape_type(Shape s) {
    TopoDS_Shape shape = fromShape(s);
    if (shape.IsNull()) {
        return -1;   // invalid or null shape
    }

    switch (shape.ShapeType()) {
        case TopAbs_EDGE:   return 0;
        case TopAbs_WIRE:   return 1;
        case TopAbs_FACE:   return 2;
        case TopAbs_SOLID:  return 3;
        default:            return 4;   // any other TopAbs type
    }
}

// ----------------------------------------------------------------
// I/O and Cleanup
// ----------------------------------------------------------------
int ccadcpp_write_step(Shape s, const char *filename) {
	if(!s || !filename) {
		return -1;
	}
	try {
		STEPControl_Writer writer;
		writer.Transfer(fromShape(s), STEPControl_AsIs);
		return (writer.Write(filename) == IFSelect_RetDone) ? 0 : -1;
	} catch(...) { return -1; }
}

int ccadcpp_write_stl(Shape s, const char *filename, float resolution) {
	if(!s || !filename) {
		return -1;
	}
	try {
		const TopoDS_Shape &shape = fromShape(s);

		// Force triangulation with a reasonable deflection
		BRepMesh_IncrementalMesh mesh(shape, resolution);
		if(!mesh.IsDone()) { // lazy evaluates.
			return -1;   // Meshing failed
		}

		StlAPI_Writer writer;
		// Optionally set to ASCII for debugging (use Standard_False)
		writer.ASCIIMode() = false; // true = ASCII, false = Binary

		Standard_Boolean success = writer.Write(shape, filename);
		return success ? 0 : -1;
	} catch(...) {
		return -1;
	}
}

// Buffer-based STL export - Step 1: Calculate size needed
int ccadcpp_stl_buffer_size(Shape s, float resolution) {
	if(!s) {
		return -1;
	}
	try {
		const TopoDS_Shape &shape = fromShape(s);

		// Triangulate the shape
		BRepMesh_IncrementalMesh mesh(shape, resolution);
		if(!mesh.IsDone()) {
			return -1;
		}

		// Write to a temporary string stream to get the size
		std::ostringstream oss(std::ios::binary);
		StlAPI_Writer writer;
		writer.ASCIIMode() = false; // Binary STL

		// OCCT's StlAPI_Writer doesn't support stream writing directly,
		// so we need to write to a temporary file first, then read its size
		// For now, use a simpler approach: estimate size
		// Binary STL format: 80 byte header + 4 bytes (triangle count) + 50 bytes per triangle

		// Count triangles
		int triangleCount = 0;
		for(TopExp_Explorer faceExp(shape, TopAbs_FACE); faceExp.More(); faceExp.Next()) {
			const TopoDS_Face &face = TopoDS::Face(faceExp.Current());
			TopLoc_Location loc;
			Handle(Poly_Triangulation) triangulation = BRep_Tool::Triangulation(face, loc);

			if(!triangulation.IsNull() && triangulation->HasGeometry()) {
				triangleCount += triangulation->NbTriangles();
			}
		}

		// Binary STL size: 80 (header) + 4 (count) + triangleCount * 50
		return 84 + (triangleCount * 50);

	} catch(...) {
		return -1;
	}
}

// Buffer-based STL export - Step 2: Write to buffer
int ccadcpp_write_stl_to_buffer(Shape s, char *buffer, int buffer_size, float resolution) {
	if(!s || !buffer || buffer_size <= 0) {
		return -1;
	}
	try {
		const TopoDS_Shape &shape = fromShape(s);

		// Triangulate the shape
		BRepMesh_IncrementalMesh mesh(shape, resolution);
		if(!mesh.IsDone()) {
			return -1;
		}

		// Write binary STL directly to buffer
		// Format: 80-byte header, 4-byte triangle count (uint32), then triangles
		// Each triangle: 12 floats (normal + 3 vertices) + 2-byte attribute = 50 bytes

		char *ptr = buffer;
		char *endPtr = buffer + buffer_size;

		// 1. Write 80-byte header
		if(ptr + 80 > endPtr) return -1;
		const char *header = "Binary STL generated by ccad/OCCT";
		std::memset(ptr, 0, 80);
		std::strncpy(ptr, header, std::min<size_t>(79, std::strlen(header)));
		ptr += 80;

		// 2. Reserve space for triangle count (will write later)
		if(ptr + 4 > endPtr) return -1;
		uint32_t *triangleCountPtr = reinterpret_cast<uint32_t*>(ptr);
		ptr += 4;

		// 3. Write triangles
		uint32_t triangleCount = 0;

		for(TopExp_Explorer faceExp(shape, TopAbs_FACE); faceExp.More(); faceExp.Next()) {
			const TopoDS_Face &face = TopoDS::Face(faceExp.Current());
			TopLoc_Location loc;
			Handle(Poly_Triangulation) triangulation = BRep_Tool::Triangulation(face, loc);

			if(triangulation.IsNull() || !triangulation->HasGeometry()) {
				continue;
			}

			const gp_Trsf &trsf = loc.Transformation();

			for(int i = 1; i <= triangulation->NbTriangles(); i++) {
				if(ptr + 50 > endPtr) return -1; // Buffer too small

				const Poly_Triangle &tri = triangulation->Triangle(i);
				int n1, n2, n3;
				tri.Get(n1, n2, n3);

				// Get vertices and transform them (node indices are 1-based)
				gp_Pnt p1 = triangulation->Node(n1).Transformed(trsf);
				gp_Pnt p2 = triangulation->Node(n2).Transformed(trsf);
				gp_Pnt p3 = triangulation->Node(n3).Transformed(trsf);

				// Check face orientation
				bool reversed = (face.Orientation() == TopAbs_REVERSED);
				if(reversed) {
					std::swap(p2, p3);
				}

				// Calculate normal
				gp_Vec v1(p1, p2);
				gp_Vec v2(p1, p3);
				gp_Vec normal = v1.Crossed(v2);
				if(normal.Magnitude() > 1e-10) {
					normal.Normalize();
				}

				// Write normal (3 floats)
				float *floatPtr = reinterpret_cast<float*>(ptr);
				floatPtr[0] = static_cast<float>(normal.X());
				floatPtr[1] = static_cast<float>(normal.Y());
				floatPtr[2] = static_cast<float>(normal.Z());

				// Write vertices (9 floats)
				floatPtr[3] = static_cast<float>(p1.X());
				floatPtr[4] = static_cast<float>(p1.Y());
				floatPtr[5] = static_cast<float>(p1.Z());

				floatPtr[6] = static_cast<float>(p2.X());
				floatPtr[7] = static_cast<float>(p2.Y());
				floatPtr[8] = static_cast<float>(p2.Z());

				floatPtr[9] = static_cast<float>(p3.X());
				floatPtr[10] = static_cast<float>(p3.Y());
				floatPtr[11] = static_cast<float>(p3.Z());

				// Write attribute bytes (2 bytes, usually 0)
				uint16_t *attrPtr = reinterpret_cast<uint16_t*>(ptr + 48);
				*attrPtr = 0;

				ptr += 50;
				triangleCount++;
			}
		}

		// 4. Write triangle count
		*triangleCountPtr = triangleCount;

		// Return actual bytes written
		return static_cast<int>(ptr - buffer);

	} catch(...) {
		return -1;
	}
}

int ccadcpp_write_iges(Shape s, const char *filename) {
	if(!s || !filename) {
		return -1;
	}
	try {
		IGESControl_Writer writer;
		Standard_Boolean ok = writer.AddShape(fromShape(s));
		if(!ok) {
			return -1;
		}

		writer.ComputeModel();
		Standard_Boolean success = writer.Write(filename);
		return success ? 0 : -1;
	} catch(...) { return -1; }
}

int ccadcpp_write_obj(Shape s, const char *filename, float resolution) {
	if(!s || !filename) {
		return -1;
	}
	try {
		const TopoDS_Shape &shape = fromShape(s);

		// 1. Ensure the shape is triangulated (Meshed)
		//    Deflection controls quality (lower = smoother).
		BRepMesh_IncrementalMesh meshGen(shape, resolution);
		if(!meshGen.IsDone()) {
			return -1;
		}

		std::ofstream file(filename);
		if(!file.is_open()) {
			return -1;
		}

		file << "# Generated by ccadcpp/OCCT Wrapper\n";
		file << std::fixed << std::setprecision(6);

		// OBJ indices are global and 1-based. We must track offsets per face.
		int global_vertex_offset = 1;

		// 2. Iterate over every face to extract its triangulation
		TopExp_Explorer expl(shape, TopAbs_FACE);
		for(; expl.More(); expl.Next()) {
			const TopoDS_Face &face = TopoDS::Face(expl.Current());
			TopLoc_Location loc;
			Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, loc);

			if(tri.IsNull()) {
				continue;
			}

			// Get nodes (vertices)
			// OCCT Poly_Triangulation nodes are 1-based in the array
			Standard_Integer nbNodes = tri->NbNodes();
			for(Standard_Integer i = 1; i <= nbNodes; ++i) {
				gp_Pnt p = tri->Node(i);
				// Apply location transformation if the face is instanced/moved
				p.Transform(loc.Transformation());
				file << "v " << p.X() << " " << p.Y() << " " << p.Z() << "\n";
			}

			// Get triangles (faces)
			Standard_Integer nbTriangles = tri->NbTriangles();
			for(Standard_Integer i = 1; i <= nbTriangles; ++i) {
				const Poly_Triangle &t = tri->Triangle(i);
				Standard_Integer n1, n2, n3;
				t.Get(n1, n2, n3);

				// Check face orientation. If reversed, flip normal by swapping indices
				if(face.Orientation() == TopAbs_REVERSED) {
					file << "f " << (n1 + global_vertex_offset - 1) << " "
					     << (n3 + global_vertex_offset - 1) << " "
					     << (n2 + global_vertex_offset - 1) << "\n";
				} else {
					file << "f " << (n1 + global_vertex_offset - 1) << " "
					     << (n2 + global_vertex_offset - 1) << " "
					     << (n3 + global_vertex_offset - 1) << "\n";
				}
			}

			// Increment offset for the next face
			global_vertex_offset += nbNodes;
		}

		file.close();
		return 0;
	} catch(...) { return -1; }
}


//// Load a STEP file.
//   * If the file contains a single root shape it is returned directly.
//   * If several roots are present they are combined into a compound.
//   * Returns nullptr on any error.
Shape ccadcpp_read_step(const char *filename)
{
    if (!filename) return nullptr;

    try {
        STEPControl_Reader reader;
        IFSelect_ReturnStatus stat = reader.ReadFile(filename);
        if (stat != IFSelect_RetDone) return nullptr;

        // Transfer all roots
        reader.TransferRoots();
        int n = reader.NbShapes();
        if (n == 0) return nullptr;

        if (n == 1) {
            TopoDS_Shape shape = reader.OneShape();
            return new TopoDS_Shape(shape);
        }

        // Multiple roots - make a compound
        TopoDS_Compound comp;
        BRep_Builder builder;
        builder.MakeCompound(comp);
        for (int i = 1; i <= n; ++i)
            builder.Add(comp, reader.Shape(i));

        return new TopoDS_Shape(comp);
    } catch (...) {
        return nullptr;
    }
}

//// Load an STL file (ASCII or binary) and return a single Shape.
// Each triangle in the STL is converted to a face by OCCT.
//
// @param filename  Path to the .stl file.
// @return          Pointer to a newly-allocated TopoDS_Shape on success,
//                  or nullptr on failure.
//
Shape ccadcpp_read_stl(const char *filename)
{
    if (!filename) return nullptr;

    try {
        TopoDS_Shape shape;                // will hold the result
        StlAPI_Reader reader;              // OCCT reader

        // StlAPI_Reader::Read() automatically detects ASCII/Binary
        if (!reader.Read(shape, filename))
            return nullptr;               // file could not be read

        // Wrap the shape in a pointer compatible with the wrapper API
        return new TopoDS_Shape(shape);
    } catch (...) {
        // Any exception (e.g. bad allocation) is swallowed - we simply return nullptr
        return nullptr;
    }
}

/// Load an IGES file - identical logic to the STEP importer.
Shape ccadcpp_read_iges(const char *filename)
{
    if (!filename) return nullptr;

    try {
        IGESControl_Reader reader;
        IFSelect_ReturnStatus stat = reader.ReadFile(filename);
        if (stat != IFSelect_RetDone) return nullptr;

        reader.TransferRoots();
        int n = reader.NbShapes();
        if (n == 0) return nullptr;

        if (n == 1) {
            TopoDS_Shape shape = reader.OneShape();
            return new TopoDS_Shape(shape);
        }

        TopoDS_Compound comp;
        BRep_Builder builder;
        builder.MakeCompound(comp);
        for (int i = 1; i <= n; ++i)
            builder.Add(comp, reader.Shape(i));

        return new TopoDS_Shape(comp);
    } catch (...) {
        return nullptr;
    }
}


//  Read an OBJ file and return an OCCT shape
Shape ccadcpp_read_obj(const char *filename)
{
    if (!filename) return nullptr;

    std::ifstream file(filename);
    if (!file.is_open()) return nullptr;

    /* ---------- 1. Parse the file ------------------------------------- */
    std::vector<gp_Pnt> vertices;
    std::vector<std::array<int,3>> triangles;

    std::string line;
    while (std::getline(file, line)) {
        // ignore comments & empty lines
        if (line.empty() || line[0] == '#') continue;

        std::istringstream iss(line);
        std::string prefix;
        iss >> prefix;

        if (prefix == "v") {                     // vertex
            double x, y, z;
            if (!(iss >> x >> y >> z)) continue;
            vertices.emplace_back(x, y, z);
        }
        else if (prefix == "f") {                 // face
            std::vector<int> idx;
            std::string token;
            while (iss >> token) {
                size_t slash = token.find('/');
                std::string idxStr = (slash == std::string::npos) ? token
                                                                   : token.substr(0, slash);
                int i = std::stoi(idxStr);

                // OBJ indices are 1-based, negative indices count from the end
                if (i < 0) i = static_cast<int>(vertices.size()) + i;
                else       i -= 1;

                if (i < 0 || i >= static_cast<int>(vertices.size())) continue;
                idx.push_back(i);
            }

            if (idx.size() < 3) continue;        // malformed face

            // triangulate polygons (fan)
            for (size_t i = 1; i + 1 < idx.size(); ++i) {
                triangles.push_back({idx[0], idx[i], idx[i+1]});
            }
        }
    }

    /* ---------- 2. Build the OCCT shape -------------------------------- */
    BRep_Builder builder;
    TopoDS_Compound compound;
    builder.MakeCompound(compound);

    for (const auto &tri : triangles) {
        const gp_Pnt &p0 = vertices[tri[0]];
        const gp_Pnt &p1 = vertices[tri[1]];
        const gp_Pnt &p2 = vertices[tri[2]];

        TopoDS_Edge e0 = BRepBuilderAPI_MakeEdge(p0, p1);
        TopoDS_Edge e1 = BRepBuilderAPI_MakeEdge(p1, p2);
        TopoDS_Edge e2 = BRepBuilderAPI_MakeEdge(p2, p0);

        BRepBuilderAPI_MakeWire mkWire;
        mkWire.Add(e0);
        mkWire.Add(e1);
        mkWire.Add(e2);
        TopoDS_Wire wire = mkWire.Wire();

        TopoDS_Face face = BRepBuilderAPI_MakeFace(wire);
        builder.Add(compound, face);
    }

    return toShape(compound);   // caller owns the returned handle
}

// ================================================================
// Point / Normal / Ray Queries
// ================================================================

int ccadcpp_closest_point(Shape shape, double px, double py, double pz,
                          double *ox, double *oy, double *oz, double *dist) {
	if(!shape || !ox || !oy || !oz) return -1;
	try {
		TopoDS_Vertex v = BRepBuilderAPI_MakeVertex(gp_Pnt(px, py, pz)).Vertex();
		BRepExtrema_DistShapeShape dss(v, fromShape(shape));
		if(!dss.IsDone() || dss.NbSolution() == 0) return -1;

		gp_Pnt closest = dss.PointOnShape2(1);
		*ox = closest.X();
		*oy = closest.Y();
		*oz = closest.Z();
		if(dist) *dist = dss.Value();
		return 0;
	} catch(...) { return -1; }
}

int ccadcpp_ray_cast(Shape shape,
                     double ox, double oy, double oz,
                     double dx, double dy, double dz,
                     double *hx, double *hy, double *hz, double *dist) {
	if(!shape || !hx || !hy || !hz) return -1;
	try {
		gp_Lin ray(gp_Pnt(ox, oy, oz), gp_Dir(dx, dy, dz));
		IntCurvesFace_ShapeIntersector intersector;
		intersector.Load(fromShape(shape), Precision::Confusion());
		intersector.Perform(ray, 0.0, RealLast());

		if(intersector.NbPnt() == 0) return 0; // no hit, return 0 hits

		// Find the closest hit
		double minDist = RealLast();
		gp_Pnt bestPt;
		for(int i = 1; i <= intersector.NbPnt(); i++) {
			double d = intersector.WParameter(i);
			if(d > 0 && d < minDist) {
				minDist = d;
				bestPt = intersector.Pnt(i);
			}
		}
		if(minDist >= RealLast()) return 0; // all hits behind ray

		*hx = bestPt.X();
		*hy = bestPt.Y();
		*hz = bestPt.Z();
		if(dist) *dist = minDist;
		return intersector.NbPnt();
	} catch(...) { return -1; }
}

int ccadcpp_surface_normal(Shape face_shape, double u, double v,
                           double *nx, double *ny, double *nz) {
	if(!face_shape || !nx || !ny || !nz) return -1;
	try {
		const TopoDS_Shape &s = fromShape(face_shape);
		if(s.ShapeType() != TopAbs_FACE) return -1;

		BRepAdaptor_Surface surf(TopoDS::Face(s));
		gp_Pnt pt;
		gp_Vec d1u, d1v;
		surf.D1(u, v, pt, d1u, d1v);
		gp_Vec normal = d1u.Crossed(d1v);
		if(normal.Magnitude() < Precision::Confusion()) return -1;
		normal.Normalize();

		// Respect face orientation
		if(s.Orientation() == TopAbs_REVERSED) normal.Reverse();

		*nx = normal.X();
		*ny = normal.Y();
		*nz = normal.Z();
		return 0;
	} catch(...) { return -1; }
}

// ================================================================
// Topology Traversal
// ================================================================

int ccadcpp_num_faces(Shape s) {
	if(!s) return 0;
	return CountShapeType(fromShape(s), TopAbs_FACE);
}

Shape ccadcpp_get_face(Shape s, int index) {
	if(!s || index < 0) return nullptr;
	try {
		int i = 0;
		for(TopExp_Explorer ex(fromShape(s), TopAbs_FACE); ex.More(); ex.Next(), i++) {
			if(i == index) return toShape(ex.Current());
		}
		return nullptr;
	} catch(...) { return nullptr; }
}

int ccadcpp_num_edges(Shape s) {
	if(!s) return 0;
	return CountShapeType(fromShape(s), TopAbs_EDGE);
}

Shape ccadcpp_get_edge(Shape s, int index) {
	if(!s || index < 0) return nullptr;
	try {
		int i = 0;
		for(TopExp_Explorer ex(fromShape(s), TopAbs_EDGE); ex.More(); ex.Next(), i++) {
			if(i == index) return toShape(ex.Current());
		}
		return nullptr;
	} catch(...) { return nullptr; }
}

int ccadcpp_num_vertices(Shape s) {
	if(!s) return 0;
	return CountShapeType(fromShape(s), TopAbs_VERTEX);
}

int ccadcpp_get_vertex(Shape s, int index, double *x, double *y, double *z) {
	if(!s || index < 0 || !x || !y || !z) return -1;
	try {
		int i = 0;
		for(TopExp_Explorer ex(fromShape(s), TopAbs_VERTEX); ex.More(); ex.Next(), i++) {
			if(i == index) {
				gp_Pnt pt = BRep_Tool::Pnt(TopoDS::Vertex(ex.Current()));
				*x = pt.X(); *y = pt.Y(); *z = pt.Z();
				return 0;
			}
		}
		return -1;
	} catch(...) { return -1; }
}

// Sample N evenly-spaced points along an edge
int ccadcpp_edge_points(Shape edge_shape, int npts, double *out_xyz) {
	if(!edge_shape || npts < 2 || !out_xyz) return -1;
	try {
		const TopoDS_Shape &s = fromShape(edge_shape);
		if(s.ShapeType() != TopAbs_EDGE) return -1;

		BRepAdaptor_Curve curve(TopoDS::Edge(s));
		double len = GCPnts_AbscissaPoint::Length(curve);
		if(len < Precision::Confusion()) return -1;

		GCPnts_UniformAbscissa sampler(curve, npts);
		if(!sampler.IsDone()) return -1;

		int actual = sampler.NbPoints();
		for(int i = 1; i <= actual && i <= npts; i++) {
			gp_Pnt pt = curve.Value(sampler.Parameter(i));
			out_xyz[(i-1)*3 + 0] = pt.X();
			out_xyz[(i-1)*3 + 1] = pt.Y();
			out_xyz[(i-1)*3 + 2] = pt.Z();
		}
		return actual < npts ? actual : npts;
	} catch(...) { return -1; }
}

// Sample NxM grid of points on a face
int ccadcpp_face_points(Shape face_shape, int nu, int nv, double *out_xyz) {
	if(!face_shape || nu < 2 || nv < 2 || !out_xyz) return -1;
	try {
		const TopoDS_Shape &s = fromShape(face_shape);
		if(s.ShapeType() != TopAbs_FACE) return -1;

		BRepAdaptor_Surface surf(TopoDS::Face(s));
		double u0 = surf.FirstUParameter();
		double u1 = surf.LastUParameter();
		double v0 = surf.FirstVParameter();
		double v1 = surf.LastVParameter();

		int idx = 0;
		for(int iv = 0; iv < nv; iv++) {
			double v = v0 + (v1 - v0) * iv / (nv - 1);
			for(int iu = 0; iu < nu; iu++) {
				double u = u0 + (u1 - u0) * iu / (nu - 1);
				gp_Pnt pt = surf.Value(u, v);
				out_xyz[idx++] = pt.X();
				out_xyz[idx++] = pt.Y();
				out_xyz[idx++] = pt.Z();
			}
		}
		return nu * nv;
	} catch(...) { return -1; }
}

// ================================================================
// Section, Offset, Shell
// ================================================================

Shape ccadcpp_section(Shape s, double px, double py, double pz,
                      double nx, double ny, double nz) {
	if(!s) return nullptr;
	try {
		gp_Pln plane(gp_Pnt(px, py, pz), gp_Dir(nx, ny, nz));
		BRepAlgoAPI_Section section(fromShape(s), plane);
		section.Build();
		if(!section.IsDone()) return nullptr;
		return toShape(section.Shape());
	} catch(...) { return nullptr; }
}

Shape ccadcpp_offset(Shape s, double distance) {
	if(!s) return nullptr;
	try {
		BRepOffsetAPI_MakeOffsetShape offsetter;
		offsetter.PerformByJoin(fromShape(s), distance, 1.0e-3);
		if(!offsetter.IsDone()) return nullptr;
		return toShape(offsetter.Shape());
	} catch(...) { return nullptr; }
}

Shape ccadcpp_shell(Shape s, double thickness) {
	if(!s) return nullptr;
	try {
		// Shell by offsetting all faces inward (no face removal)
		NCollection_List<TopoDS_Shape> facesToRemove; // empty = shell all faces
		BRepOffsetAPI_MakeThickSolid hollower;
		hollower.MakeThickSolidByJoin(fromShape(s), facesToRemove,
		                              -thickness, 1.0e-3);
		if(!hollower.IsDone()) return nullptr;
		return toShape(hollower.Shape());
	} catch(...) { return nullptr; }
}

// ================================================================
// Generalized Spline
// ================================================================

Shape ccadcpp_spline_wire(const double *pts, size_t npts, int order) {
	if(!pts || npts < 2 || order < 1) return nullptr;
	try {
		TColgp_Array1OfPnt points(1, (int)npts);
		for(size_t i = 0; i < npts; i++) {
			points.SetValue((int)i + 1,
				gp_Pnt(pts[i*3], pts[i*3+1], pts[i*3+2]));
		}

		// Clamp order to valid range
		int degree = order;
		if(degree > (int)npts - 1) degree = (int)npts - 1;
		if(degree < 1) degree = 1;
		if(degree > 10) degree = 10;

		GeomAPI_PointsToBSpline fitter(points, degree, degree);
		if(!fitter.IsDone()) return nullptr;

		Handle(Geom_BSplineCurve) curve = fitter.Curve();
		TopoDS_Edge edge = BRepBuilderAPI_MakeEdge(curve);
		BRepBuilderAPI_MakeWire mkWire(edge);
		return toShape(mkWire.Wire());
	} catch(...) { return nullptr; }
}

// ================================================================
// Triangle Extraction (raw mesh buffer)
// ================================================================

int ccadcpp_get_triangles(Shape s, float resolution,
                          float *verts, int *indices,
                          int max_tris, int *out_nverts, int *out_ntris) {
	if(!s) return -1;
	try {
		const TopoDS_Shape &shape = fromShape(s);

		// Tessellate
		BRepMesh_IncrementalMesh mesher(shape, (double)resolution);
		mesher.Perform();

		// First pass: count totals
		int totalVerts = 0;
		int totalTris = 0;
		for(TopExp_Explorer faceExp(shape, TopAbs_FACE); faceExp.More(); faceExp.Next()) {
			TopoDS_Face face = TopoDS::Face(faceExp.Current());
			TopLoc_Location loc;
			Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, loc);
			if(tri.IsNull()) continue;
			totalVerts += tri->NbNodes();
			totalTris += tri->NbTriangles();
		}

		if(out_nverts) *out_nverts = totalVerts;
		if(out_ntris) *out_ntris = totalTris;

		// If caller just wants counts, return early
		if(!verts && !indices) return 0;
		if(totalTris > max_tris) return -2; // buffer too small

		// Second pass: extract data
		int vertOffset = 0;
		int triIdx = 0;
		for(TopExp_Explorer faceExp(shape, TopAbs_FACE); faceExp.More(); faceExp.Next()) {
			TopoDS_Face face = TopoDS::Face(faceExp.Current());
			TopLoc_Location loc;
			Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, loc);
			if(tri.IsNull()) continue;

			gp_Trsf trsf = loc.IsIdentity() ? gp_Trsf() : loc.Transformation();
			bool reversed = (face.Orientation() == TopAbs_REVERSED);

			// Vertices
			if(verts) {
				for(int i = 1; i <= tri->NbNodes(); i++) {
					gp_Pnt pt = tri->Node(i).Transformed(trsf);
					verts[(vertOffset + i - 1) * 3 + 0] = (float)pt.X();
					verts[(vertOffset + i - 1) * 3 + 1] = (float)pt.Y();
					verts[(vertOffset + i - 1) * 3 + 2] = (float)pt.Z();
				}
			}

			// Triangles (with vertex offset and winding order)
			if(indices) {
				for(int i = 1; i <= tri->NbTriangles(); i++) {
					int n1, n2, n3;
					tri->Triangle(i).Get(n1, n2, n3);
					// 0-based indices with global offset
					if(reversed) {
						indices[triIdx * 3 + 0] = vertOffset + n1 - 1;
						indices[triIdx * 3 + 1] = vertOffset + n3 - 1;
						indices[triIdx * 3 + 2] = vertOffset + n2 - 1;
					} else {
						indices[triIdx * 3 + 0] = vertOffset + n1 - 1;
						indices[triIdx * 3 + 1] = vertOffset + n2 - 1;
						indices[triIdx * 3 + 2] = vertOffset + n3 - 1;
					}
					triIdx++;
				}
			}

			vertOffset += tri->NbNodes();
		}

		return 0;
	} catch(...) { return -1; }
}

// ================================================================
// Compound / Explode
// ================================================================

Shape ccadcpp_compound(const Shape *shapes, size_t n) {
	if(!shapes || n == 0) return nullptr;
	try {
		TopoDS_Compound comp;
		BRep_Builder builder;
		builder.MakeCompound(comp);
		for(size_t i = 0; i < n; i++) {
			if(shapes[i]) builder.Add(comp, fromShape(shapes[i]));
		}
		return toShape(comp);
	} catch(...) { return nullptr; }
}

int ccadcpp_explode(Shape compound, Shape *out, size_t max_out) {
	if(!compound || !out || max_out == 0) return -1;
	try {
		int count = 0;
		for(TopoDS_Iterator it(fromShape(compound)); it.More(); it.Next()) {
			if((size_t)count >= max_out) break;
			out[count++] = toShape(it.Value());
		}
		return count;
	} catch(...) { return -1; }
}

// ================================================================
// Implicit Function Evaluation (Marching Cubes → B-Rep)
// ================================================================
//
// Evaluates a user-supplied signed distance function on a uniform 3D grid,
// extracts the iso-surface at f=0 using marching cubes, then converts the
// triangle mesh to an OCCT B-Rep solid via sewing.
//
// The SDF grid evaluation loop is written for compiler auto-vectorization:
// - Flat array layout, no pointer aliasing
// - Simple index arithmetic
// - No branches in the inner evaluation loop

// Marching cubes edge table: for each of the 256 cube configurations,
// a 12-bit mask indicating which edges are intersected.
static const unsigned short mc_edge_table[256] = {
	0x000, 0x109, 0x203, 0x30a, 0x406, 0x50f, 0x605, 0x70c,
	0x80c, 0x905, 0xa0f, 0xb06, 0xc0a, 0xd03, 0xe09, 0xf00,
	0x190, 0x099, 0x393, 0x29a, 0x596, 0x49f, 0x795, 0x69c,
	0x99c, 0x895, 0xb9f, 0xa96, 0xd9a, 0xc93, 0xf99, 0xe90,
	0x230, 0x339, 0x033, 0x13a, 0x636, 0x73f, 0x435, 0x53c,
	0xa3c, 0xb35, 0x83f, 0x936, 0xe3a, 0xf33, 0xc39, 0xd30,
	0x3a0, 0x2a9, 0x1a3, 0x0aa, 0x7a6, 0x6af, 0x5a5, 0x4ac,
	0xbac, 0xaa5, 0x9af, 0x8a6, 0xfaa, 0xea3, 0xda9, 0xca0,
	0x460, 0x569, 0x663, 0x76a, 0x066, 0x16f, 0x265, 0x36c,
	0xc6c, 0xd65, 0xe6f, 0xf66, 0x86a, 0x963, 0xa69, 0xb60,
	0x5f0, 0x4f9, 0x7f3, 0x6fa, 0x1f6, 0x0ff, 0x3f5, 0x2fc,
	0xdfc, 0xcf5, 0xfff, 0xef6, 0x9fa, 0x8f3, 0xbf9, 0xaf0,
	0x650, 0x759, 0x453, 0x55a, 0x256, 0x35f, 0x055, 0x15c,
	0xe5c, 0xf55, 0xc5f, 0xd56, 0xa5a, 0xb53, 0x859, 0x950,
	0x7c0, 0x6c9, 0x5c3, 0x4ca, 0x3c6, 0x2cf, 0x1c5, 0x0cc,
	0xfcc, 0xec5, 0xdcf, 0xcc6, 0xbca, 0xac3, 0x9c9, 0x8c0,
	0x8c0, 0x9c9, 0xac3, 0xbca, 0xcc6, 0xdcf, 0xec5, 0xfcc,
	0x0cc, 0x1c5, 0x2cf, 0x3c6, 0x4ca, 0x5c3, 0x6c9, 0x7c0,
	0x950, 0x859, 0xb53, 0xa5a, 0xd56, 0xc5f, 0xf55, 0xe5c,
	0x15c, 0x055, 0x35f, 0x256, 0x55a, 0x453, 0x759, 0x650,
	0xaf0, 0xbf9, 0x8f3, 0x9fa, 0xef6, 0xfff, 0xcf5, 0xdfc,
	0x2fc, 0x3f5, 0x0ff, 0x1f6, 0x6fa, 0x7f3, 0x4f9, 0x5f0,
	0xb60, 0xa69, 0x963, 0x86a, 0xf66, 0xe6f, 0xd65, 0xc6c,
	0x36c, 0x265, 0x16f, 0x066, 0x76a, 0x663, 0x569, 0x460,
	0xca0, 0xda9, 0xea3, 0xfaa, 0x8a6, 0x9af, 0xaa5, 0xbac,
	0x4ac, 0x5a5, 0x6af, 0x7a6, 0x0aa, 0x1a3, 0x2a9, 0x3a0,
	0xd30, 0xc39, 0xf33, 0xe3a, 0x936, 0x83f, 0xb35, 0xa3c,
	0x53c, 0x435, 0x73f, 0x636, 0x13a, 0x033, 0x339, 0x230,
	0xe90, 0xf99, 0xc93, 0xd9a, 0xa96, 0xb9f, 0x895, 0x99c,
	0x69c, 0x795, 0x49f, 0x596, 0x29a, 0x393, 0x099, 0x190,
	0xf00, 0xe09, 0xd03, 0xc0a, 0xb06, 0xa0f, 0x905, 0x80c,
	0x70c, 0x605, 0x50f, 0x406, 0x30a, 0x203, 0x109, 0x000
};

// Marching cubes triangle table: for each of the 256 cube configurations,
// up to 5 triangles (15 edge indices), terminated by -1.
static const int mc_tri_table[256][16] = {
	{-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{0,8,3,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{0,1,9,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{1,8,3,9,8,1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{1,2,10,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{0,8,3,1,2,10,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{9,2,10,0,2,9,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{2,8,3,2,10,8,10,9,8,-1,-1,-1,-1,-1,-1,-1},
	{3,11,2,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{0,11,2,8,11,0,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{1,9,0,2,3,11,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{1,11,2,1,9,11,9,8,11,-1,-1,-1,-1,-1,-1,-1},
	{3,10,1,11,10,3,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{0,10,1,0,8,10,8,11,10,-1,-1,-1,-1,-1,-1,-1},
	{3,9,0,3,11,9,11,10,9,-1,-1,-1,-1,-1,-1,-1},
	{9,8,10,10,8,11,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{4,7,8,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{4,3,0,7,3,4,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{0,1,9,8,4,7,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{4,1,9,4,7,1,7,3,1,-1,-1,-1,-1,-1,-1,-1},
	{1,2,10,8,4,7,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{3,4,7,3,0,4,1,2,10,-1,-1,-1,-1,-1,-1,-1},
	{9,2,10,9,0,2,8,4,7,-1,-1,-1,-1,-1,-1,-1},
	{2,10,9,2,9,7,2,7,3,7,9,4,-1,-1,-1,-1},
	{8,4,7,3,11,2,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{11,4,7,11,2,4,2,0,4,-1,-1,-1,-1,-1,-1,-1},
	{9,0,1,8,4,7,2,3,11,-1,-1,-1,-1,-1,-1,-1},
	{4,7,11,9,4,11,9,11,2,9,2,1,-1,-1,-1,-1},
	{3,10,1,3,11,10,7,8,4,-1,-1,-1,-1,-1,-1,-1},
	{1,11,10,1,4,11,1,0,4,7,11,4,-1,-1,-1,-1},
	{4,7,8,9,0,11,9,11,10,11,0,3,-1,-1,-1,-1},
	{4,7,11,4,11,9,9,11,10,-1,-1,-1,-1,-1,-1,-1},
	{9,5,4,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{9,5,4,0,8,3,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{0,5,4,1,5,0,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{8,5,4,8,3,5,3,1,5,-1,-1,-1,-1,-1,-1,-1},
	{1,2,10,9,5,4,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{3,0,8,1,2,10,4,9,5,-1,-1,-1,-1,-1,-1,-1},
	{5,2,10,5,4,2,4,0,2,-1,-1,-1,-1,-1,-1,-1},
	{2,10,5,3,2,5,3,5,4,3,4,8,-1,-1,-1,-1},
	{9,5,4,2,3,11,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{0,11,2,0,8,11,4,9,5,-1,-1,-1,-1,-1,-1,-1},
	{0,5,4,0,1,5,2,3,11,-1,-1,-1,-1,-1,-1,-1},
	{2,1,5,2,5,8,2,8,11,4,8,5,-1,-1,-1,-1},
	{10,3,11,10,1,3,9,5,4,-1,-1,-1,-1,-1,-1,-1},
	{4,9,5,0,8,1,8,10,1,8,11,10,-1,-1,-1,-1},
	{5,4,0,5,0,11,5,11,10,11,0,3,-1,-1,-1,-1},
	{5,4,8,5,8,10,10,8,11,-1,-1,-1,-1,-1,-1,-1},
	{9,7,8,5,7,9,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{9,3,0,9,5,3,5,7,3,-1,-1,-1,-1,-1,-1,-1},
	{0,7,8,0,1,7,1,5,7,-1,-1,-1,-1,-1,-1,-1},
	{1,5,3,3,5,7,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{9,7,8,9,5,7,10,1,2,-1,-1,-1,-1,-1,-1,-1},
	{10,1,2,9,5,0,5,3,0,5,7,3,-1,-1,-1,-1},
	{8,0,2,8,2,5,8,5,7,10,5,2,-1,-1,-1,-1},
	{2,10,5,2,5,3,3,5,7,-1,-1,-1,-1,-1,-1,-1},
	{7,9,5,7,8,9,3,11,2,-1,-1,-1,-1,-1,-1,-1},
	{9,5,7,9,7,2,9,2,0,2,7,11,-1,-1,-1,-1},
	{2,3,11,0,1,8,1,7,8,1,5,7,-1,-1,-1,-1},
	{11,2,1,11,1,7,7,1,5,-1,-1,-1,-1,-1,-1,-1},
	{9,5,8,8,5,7,10,1,3,10,3,11,-1,-1,-1,-1},
	{5,7,0,5,0,9,7,11,0,1,0,10,11,10,0,-1},
	{11,10,0,11,0,3,10,5,0,8,0,7,5,7,0,-1},
	{11,10,5,7,11,5,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{10,6,5,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{0,8,3,5,10,6,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{9,0,1,5,10,6,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{1,8,3,1,9,8,5,10,6,-1,-1,-1,-1,-1,-1,-1},
	{1,6,5,2,6,1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{1,6,5,1,2,6,3,0,8,-1,-1,-1,-1,-1,-1,-1},
	{9,6,5,9,0,6,0,2,6,-1,-1,-1,-1,-1,-1,-1},
	{5,9,8,5,8,2,5,2,6,3,2,8,-1,-1,-1,-1},
	{2,3,11,10,6,5,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{11,0,8,11,2,0,10,6,5,-1,-1,-1,-1,-1,-1,-1},
	{0,1,9,2,3,11,5,10,6,-1,-1,-1,-1,-1,-1,-1},
	{5,10,6,1,9,2,9,11,2,9,8,11,-1,-1,-1,-1},
	{6,3,11,6,5,3,5,1,3,-1,-1,-1,-1,-1,-1,-1},
	{0,8,11,0,11,5,0,5,1,5,11,6,-1,-1,-1,-1},
	{3,11,6,0,3,6,0,6,5,0,5,9,-1,-1,-1,-1},
	{6,5,9,6,9,11,11,9,8,-1,-1,-1,-1,-1,-1,-1},
	{5,10,6,4,7,8,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{4,3,0,4,7,3,6,5,10,-1,-1,-1,-1,-1,-1,-1},
	{1,9,0,5,10,6,8,4,7,-1,-1,-1,-1,-1,-1,-1},
	{10,6,5,1,9,7,1,7,3,7,9,4,-1,-1,-1,-1},
	{6,1,2,6,5,1,4,7,8,-1,-1,-1,-1,-1,-1,-1},
	{1,2,5,5,2,6,3,0,4,3,4,7,-1,-1,-1,-1},
	{8,4,7,9,0,5,0,6,5,0,2,6,-1,-1,-1,-1},
	{7,3,9,7,9,4,3,2,9,5,9,6,2,6,9,-1},
	{3,11,2,7,8,4,10,6,5,-1,-1,-1,-1,-1,-1,-1},
	{5,10,6,4,7,2,4,2,0,2,7,11,-1,-1,-1,-1},
	{0,1,9,4,7,8,2,3,11,5,10,6,-1,-1,-1,-1},
	{9,2,1,9,11,2,9,4,11,7,11,4,5,10,6,-1},
	{8,4,7,3,11,5,3,5,1,5,11,6,-1,-1,-1,-1},
	{5,1,11,5,11,6,1,0,11,7,11,4,0,4,11,-1},
	{0,5,9,0,6,5,0,3,6,11,6,3,8,4,7,-1},
	{6,5,9,6,9,11,4,7,9,7,11,9,-1,-1,-1,-1},
	{10,4,9,6,4,10,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{4,10,6,4,9,10,0,8,3,-1,-1,-1,-1,-1,-1,-1},
	{10,0,1,10,6,0,6,4,0,-1,-1,-1,-1,-1,-1,-1},
	{8,3,1,8,1,6,8,6,4,6,1,10,-1,-1,-1,-1},
	{1,4,9,1,2,4,2,6,4,-1,-1,-1,-1,-1,-1,-1},
	{3,0,8,1,2,9,2,4,9,2,6,4,-1,-1,-1,-1},
	{0,2,4,4,2,6,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{8,3,2,8,2,4,4,2,6,-1,-1,-1,-1,-1,-1,-1},
	{10,4,9,10,6,4,11,2,3,-1,-1,-1,-1,-1,-1,-1},
	{0,8,2,2,8,11,4,9,10,4,10,6,-1,-1,-1,-1},
	{3,11,2,0,1,6,0,6,4,6,1,10,-1,-1,-1,-1},
	{6,4,1,6,1,10,4,8,1,2,1,11,8,11,1,-1},
	{9,6,4,9,3,6,9,1,3,11,6,3,-1,-1,-1,-1},
	{8,11,1,8,1,0,11,6,1,9,1,4,6,4,1,-1},
	{3,11,6,3,6,0,0,6,4,-1,-1,-1,-1,-1,-1,-1},
	{6,4,8,11,6,8,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{7,10,6,7,8,10,8,9,10,-1,-1,-1,-1,-1,-1,-1},
	{0,7,3,0,10,7,0,9,10,6,7,10,-1,-1,-1,-1},
	{10,6,7,1,10,7,1,7,8,1,8,0,-1,-1,-1,-1},
	{10,6,7,10,7,1,1,7,3,-1,-1,-1,-1,-1,-1,-1},
	{1,2,6,1,6,8,1,8,9,8,6,7,-1,-1,-1,-1},
	{2,6,9,2,9,1,6,7,9,0,9,3,7,3,9,-1},
	{7,8,0,7,0,6,6,0,2,-1,-1,-1,-1,-1,-1,-1},
	{7,3,2,6,7,2,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{2,3,11,10,6,8,10,8,9,8,6,7,-1,-1,-1,-1},
	{2,0,7,2,7,11,0,9,7,6,7,10,9,10,7,-1},
	{1,8,0,1,7,8,1,10,7,6,7,10,2,3,11,-1},
	{11,2,1,11,1,7,10,6,1,6,7,1,-1,-1,-1,-1},
	{8,9,6,8,6,7,9,1,6,11,6,3,1,3,6,-1},
	{0,9,1,11,6,7,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{7,8,0,7,0,6,3,11,0,11,6,0,-1,-1,-1,-1},
	{7,11,6,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{7,6,11,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{3,0,8,11,7,6,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{0,1,9,11,7,6,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{8,1,9,8,3,1,11,7,6,-1,-1,-1,-1,-1,-1,-1},
	{10,1,2,6,11,7,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{1,2,10,3,0,8,6,11,7,-1,-1,-1,-1,-1,-1,-1},
	{2,9,0,2,10,9,6,11,7,-1,-1,-1,-1,-1,-1,-1},
	{6,11,7,2,10,3,10,8,3,10,9,8,-1,-1,-1,-1},
	{7,2,3,6,2,7,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{7,0,8,7,6,0,6,2,0,-1,-1,-1,-1,-1,-1,-1},
	{2,7,6,2,3,7,0,1,9,-1,-1,-1,-1,-1,-1,-1},
	{1,6,2,1,8,6,1,9,8,8,7,6,-1,-1,-1,-1},
	{10,7,6,10,1,7,1,3,7,-1,-1,-1,-1,-1,-1,-1},
	{10,7,6,1,7,10,1,8,7,1,0,8,-1,-1,-1,-1},
	{0,3,7,0,7,10,0,10,9,6,10,7,-1,-1,-1,-1},
	{7,6,10,7,10,8,8,10,9,-1,-1,-1,-1,-1,-1,-1},
	{6,8,4,11,8,6,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{3,6,11,3,0,6,0,4,6,-1,-1,-1,-1,-1,-1,-1},
	{8,6,11,8,4,6,9,0,1,-1,-1,-1,-1,-1,-1,-1},
	{9,4,6,9,6,3,9,3,1,11,3,6,-1,-1,-1,-1},
	{6,8,4,6,11,8,2,10,1,-1,-1,-1,-1,-1,-1,-1},
	{1,2,10,3,0,11,0,6,11,0,4,6,-1,-1,-1,-1},
	{4,11,8,4,6,11,0,2,9,2,10,9,-1,-1,-1,-1},
	{10,9,3,10,3,2,9,4,3,11,3,6,4,6,3,-1},
	{8,2,3,8,4,2,4,6,2,-1,-1,-1,-1,-1,-1,-1},
	{0,4,2,4,6,2,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{1,9,0,2,3,4,2,4,6,4,3,8,-1,-1,-1,-1},
	{1,9,4,1,4,2,2,4,6,-1,-1,-1,-1,-1,-1,-1},
	{8,1,3,8,6,1,8,4,6,6,10,1,-1,-1,-1,-1},
	{10,1,0,10,0,6,6,0,4,-1,-1,-1,-1,-1,-1,-1},
	{4,6,3,4,3,8,6,10,3,0,3,9,10,9,3,-1},
	{10,9,4,6,10,4,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{4,9,5,7,6,11,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{0,8,3,4,9,5,11,7,6,-1,-1,-1,-1,-1,-1,-1},
	{5,0,1,5,4,0,7,6,11,-1,-1,-1,-1,-1,-1,-1},
	{11,7,6,8,3,4,3,5,4,3,1,5,-1,-1,-1,-1},
	{9,5,4,10,1,2,7,6,11,-1,-1,-1,-1,-1,-1,-1},
	{6,11,7,1,2,10,0,8,3,4,9,5,-1,-1,-1,-1},
	{7,6,11,5,4,10,4,2,10,4,0,2,-1,-1,-1,-1},
	{3,4,8,3,5,4,3,2,5,10,5,2,11,7,6,-1},
	{7,2,3,7,6,2,5,4,9,-1,-1,-1,-1,-1,-1,-1},
	{9,5,4,0,8,6,0,6,2,6,8,7,-1,-1,-1,-1},
	{3,6,2,3,7,6,1,5,0,5,4,0,-1,-1,-1,-1},
	{6,2,8,6,8,7,2,1,8,4,8,5,1,5,8,-1},
	{9,5,4,10,1,6,1,7,6,1,3,7,-1,-1,-1,-1},
	{1,6,10,1,7,6,1,0,7,8,7,0,9,5,4,-1},
	{4,0,10,4,10,5,0,3,10,6,10,7,3,7,10,-1},
	{7,6,10,7,10,8,5,4,10,4,8,10,-1,-1,-1,-1},
	{6,9,5,6,11,9,11,8,9,-1,-1,-1,-1,-1,-1,-1},
	{3,6,11,0,6,3,0,5,6,0,9,5,-1,-1,-1,-1},
	{0,11,8,0,5,11,0,1,5,5,6,11,-1,-1,-1,-1},
	{6,11,3,6,3,5,5,3,1,-1,-1,-1,-1,-1,-1,-1},
	{1,2,10,9,5,11,9,11,8,11,5,6,-1,-1,-1,-1},
	{0,11,3,0,6,11,0,9,6,5,6,9,1,2,10,-1},
	{11,8,5,11,5,6,8,0,5,10,5,2,0,2,5,-1},
	{6,11,3,6,3,5,2,10,3,10,5,3,-1,-1,-1,-1},
	{5,8,9,5,2,8,5,6,2,3,8,2,-1,-1,-1,-1},
	{9,5,6,9,6,0,0,6,2,-1,-1,-1,-1,-1,-1,-1},
	{1,5,8,1,8,0,5,6,8,3,8,2,6,2,8,-1},
	{1,5,6,2,1,6,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{1,3,6,1,6,10,3,8,6,5,6,9,8,9,6,-1},
	{10,1,0,10,0,6,9,5,0,5,6,0,-1,-1,-1,-1},
	{0,3,8,5,6,10,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{10,5,6,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{11,5,10,7,5,11,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{11,5,10,11,7,5,8,3,0,-1,-1,-1,-1,-1,-1,-1},
	{5,11,7,5,10,11,1,9,0,-1,-1,-1,-1,-1,-1,-1},
	{10,7,5,10,11,7,9,8,1,8,3,1,-1,-1,-1,-1},
	{11,1,2,11,7,1,7,5,1,-1,-1,-1,-1,-1,-1,-1},
	{0,8,3,1,2,7,1,7,5,7,2,11,-1,-1,-1,-1},
	{9,7,5,9,2,7,9,0,2,2,11,7,-1,-1,-1,-1},
	{7,5,2,7,2,11,5,9,2,3,2,8,9,8,2,-1},
	{2,5,10,2,3,5,3,7,5,-1,-1,-1,-1,-1,-1,-1},
	{8,2,0,8,5,2,8,7,5,10,2,5,-1,-1,-1,-1},
	{9,0,1,5,10,3,5,3,7,3,10,2,-1,-1,-1,-1},
	{9,8,2,9,2,1,8,7,2,10,2,5,7,5,2,-1},
	{1,3,5,3,7,5,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{0,8,7,0,7,1,1,7,5,-1,-1,-1,-1,-1,-1,-1},
	{9,0,3,9,3,5,5,3,7,-1,-1,-1,-1,-1,-1,-1},
	{9,8,7,5,9,7,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{5,8,4,5,10,8,10,11,8,-1,-1,-1,-1,-1,-1,-1},
	{5,0,4,5,11,0,5,10,11,11,3,0,-1,-1,-1,-1},
	{0,1,9,8,4,10,8,10,11,10,4,5,-1,-1,-1,-1},
	{10,11,4,10,4,5,11,3,4,9,4,1,3,1,4,-1},
	{2,5,1,2,8,5,2,11,8,4,5,8,-1,-1,-1,-1},
	{0,4,11,0,11,3,4,5,11,2,11,1,5,1,11,-1},
	{0,2,5,0,5,9,2,11,5,4,5,8,11,8,5,-1},
	{9,4,5,2,11,3,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{2,5,10,3,5,2,3,4,5,3,8,4,-1,-1,-1,-1},
	{5,10,2,5,2,4,4,2,0,-1,-1,-1,-1,-1,-1,-1},
	{3,10,2,3,5,10,3,8,5,4,5,8,0,1,9,-1},
	{5,10,2,5,2,4,1,9,2,9,4,2,-1,-1,-1,-1},
	{8,4,5,8,5,3,3,5,1,-1,-1,-1,-1,-1,-1,-1},
	{0,4,5,1,0,5,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{8,4,5,8,5,3,9,0,5,0,3,5,-1,-1,-1,-1},
	{9,4,5,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{4,11,7,4,9,11,9,10,11,-1,-1,-1,-1,-1,-1,-1},
	{0,8,3,4,9,7,9,11,7,9,10,11,-1,-1,-1,-1},
	{1,10,11,1,11,4,1,4,0,7,4,11,-1,-1,-1,-1},
	{3,1,4,3,4,8,1,10,4,7,4,11,10,11,4,-1},
	{4,11,7,9,11,4,9,2,11,9,1,2,-1,-1,-1,-1},
	{9,7,4,9,11,7,9,1,11,2,11,1,0,8,3,-1},
	{11,7,4,11,4,2,2,4,0,-1,-1,-1,-1,-1,-1,-1},
	{11,7,4,11,4,2,8,3,4,3,2,4,-1,-1,-1,-1},
	{2,9,10,2,7,9,2,3,7,7,4,9,-1,-1,-1,-1},
	{9,10,7,9,7,4,10,2,7,8,7,0,2,0,7,-1},
	{3,7,10,3,10,2,7,4,10,1,10,0,4,0,10,-1},
	{1,10,2,8,7,4,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{4,9,1,4,1,7,7,1,3,-1,-1,-1,-1,-1,-1,-1},
	{4,9,1,4,1,7,0,8,1,8,7,1,-1,-1,-1,-1},
	{4,0,3,7,4,3,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{4,8,7,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{9,10,8,10,11,8,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{3,0,9,3,9,11,11,9,10,-1,-1,-1,-1,-1,-1,-1},
	{0,1,10,0,10,8,8,10,11,-1,-1,-1,-1,-1,-1,-1},
	{3,1,10,11,3,10,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{1,2,11,1,11,9,9,11,8,-1,-1,-1,-1,-1,-1,-1},
	{3,0,9,3,9,11,1,2,9,2,11,9,-1,-1,-1,-1},
	{0,2,11,8,0,11,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{3,2,11,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{2,3,8,2,8,10,10,8,9,-1,-1,-1,-1,-1,-1,-1},
	{9,10,2,0,9,2,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{2,3,8,2,8,10,0,1,8,1,10,8,-1,-1,-1,-1},
	{1,10,2,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{1,3,8,9,1,8,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{0,9,1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{0,3,8,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1},
	{-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1}
};

// Edge-to-vertex mapping: each edge connects two of the 8 cube corners
static const int mc_edge_conn[12][2] = {
	{0,1}, {1,2}, {2,3}, {3,0},
	{4,5}, {5,6}, {6,7}, {7,4},
	{0,4}, {1,5}, {2,6}, {3,7}
};

Shape ccadcpp_eval_implicit(ccad_implicit_fn fn, void *user_data,
                            double x_min, double y_min, double z_min,
                            double x_max, double y_max, double z_max,
                            double cell_size) {
	if(!fn || cell_size <= 0.0) return nullptr;

	try {
		// Grid dimensions
		int nx = (int)ceil((x_max - x_min) / cell_size) + 1;
		int ny = (int)ceil((y_max - y_min) / cell_size) + 1;
		int nz = (int)ceil((z_max - z_min) / cell_size) + 1;

		if(nx < 2 || ny < 2 || nz < 2) return nullptr;
		if((long long)nx * ny * nz > 100000000LL) return nullptr; // sanity limit: 100M voxels

		// ---- Phase 1: Evaluate SDF on grid ----
		// Flat array for vectorization-friendly access
		std::vector<float> grid(nx * ny * nz);

		// Evaluate in z-major order (good cache locality for marching cubes)
		for(int iz = 0; iz < nz; iz++) {
			double z = z_min + iz * cell_size;
			for(int iy = 0; iy < ny; iy++) {
				double y = y_min + iy * cell_size;
				for(int ix = 0; ix < nx; ix++) {
					double x = x_min + ix * cell_size;
					grid[iz * ny * nx + iy * nx + ix] = fn(x, y, z, user_data);
				}
			}
		}

		// ---- Phase 2: Marching cubes ----
		// Output buffers - pre-estimate capacity
		int est_tris = (nx-1) * (ny-1) * (nz-1) / 4; // rough estimate
		if(est_tris < 1024) est_tris = 1024;
		std::vector<float> out_verts;
		std::vector<int> out_indices;
		out_verts.reserve(est_tris * 9);   // 3 verts * 3 coords
		out_indices.reserve(est_tris * 3);

		// Vertex deduplication via edge-based indexing
		// Key: encode edge as (lower_grid_index * 12 + edge_within_cell)
		// Use a hash map for dedup
		struct EdgeHash {
			size_t operator()(int64_t key) const {
				return (size_t)(key * 2654435761ULL);
			}
		};
		std::unordered_map<int64_t, int, EdgeHash> edge_to_vertex;
		edge_to_vertex.reserve(est_tris * 3);

		// Corner offsets in the flat grid: dx, dy, dz for each of 8 cube corners
		//   0:(0,0,0) 1:(1,0,0) 2:(1,1,0) 3:(0,1,0)
		//   4:(0,0,1) 5:(1,0,1) 6:(1,1,1) 7:(0,1,1)
		const int corner_dx[8] = {0,1,1,0, 0,1,1,0};
		const int corner_dy[8] = {0,0,1,1, 0,0,1,1};
		const int corner_dz[8] = {0,0,0,0, 1,1,1,1};

		for(int iz = 0; iz < nz - 1; iz++) {
			for(int iy = 0; iy < ny - 1; iy++) {
				for(int ix = 0; ix < nx - 1; ix++) {
					// Read 8 corner values
					float val[8];
					for(int c = 0; c < 8; c++) {
						int gx = ix + corner_dx[c];
						int gy = iy + corner_dy[c];
						int gz = iz + corner_dz[c];
						val[c] = grid[gz * ny * nx + gy * nx + gx];
					}

					// Compute cube index
					int cube_index = 0;
					for(int c = 0; c < 8; c++) {
						if(val[c] < 0.0f) cube_index |= (1 << c);
					}

					if(cube_index == 0 || cube_index == 255) continue;

					unsigned short edges = mc_edge_table[cube_index];

					// For each intersected edge, compute or retrieve vertex
					int edge_verts[12];

					for(int e = 0; e < 12; e++) {
						if(!(edges & (1 << e))) continue;

						int c0 = mc_edge_conn[e][0];
						int c1 = mc_edge_conn[e][1];

						// Global grid coords of edge endpoints
						int gx0 = ix + corner_dx[c0], gy0 = iy + corner_dy[c0], gz0 = iz + corner_dz[c0];
						int gx1 = ix + corner_dx[c1], gy1 = iy + corner_dy[c1], gz1 = iz + corner_dz[c1];

						// Canonical edge key: use lower grid index + direction
						// Each edge is shared by up to 4 cells, so we canonicalize
						int gi0 = gz0 * ny * nx + gy0 * nx + gx0;
						int gi1 = gz1 * ny * nx + gy1 * nx + gx1;
						int64_t edge_key;
						if(gi0 < gi1) {
							edge_key = (int64_t)gi0 * 3;
							// Determine direction: x=0, y=1, z=2
							if(gx1 > gx0) edge_key += 0;
							else if(gy1 > gy0) edge_key += 1;
							else edge_key += 2;
						} else {
							edge_key = (int64_t)gi1 * 3;
							if(gx0 > gx1) edge_key += 0;
							else if(gy0 > gy1) edge_key += 1;
							else edge_key += 2;
						}

						auto it = edge_to_vertex.find(edge_key);
						if(it != edge_to_vertex.end()) {
							edge_verts[e] = it->second;
						} else {
							// Interpolate position
							float v0 = val[c0], v1 = val[c1];
							float t = v0 / (v0 - v1);
							if(t < 0.0f) t = 0.0f;
							if(t > 1.0f) t = 1.0f;

							float px = (float)(x_min + gx0 * cell_size) + t * (float)((gx1 - gx0) * cell_size);
							float py = (float)(y_min + gy0 * cell_size) + t * (float)((gy1 - gy0) * cell_size);
							float pz = (float)(z_min + gz0 * cell_size) + t * (float)((gz1 - gz0) * cell_size);

							int vi = (int)(out_verts.size() / 3);
							out_verts.push_back(px);
							out_verts.push_back(py);
							out_verts.push_back(pz);

							edge_to_vertex[edge_key] = vi;
							edge_verts[e] = vi;
						}
					}

					// Emit triangles
					const int *tri = mc_tri_table[cube_index];
					for(int t = 0; tri[t] != -1; t += 3) {
						out_indices.push_back(edge_verts[tri[t]]);
						out_indices.push_back(edge_verts[tri[t+1]]);
						out_indices.push_back(edge_verts[tri[t+2]]);
					}
				}
			}
		}

		int num_verts = (int)(out_verts.size() / 3);
		int num_tris = (int)(out_indices.size() / 3);

		if(num_tris == 0) return nullptr;

		// ---- Phase 3: Convert triangle mesh to B-Rep ----
		// Build a Poly_Triangulation directly and attach it to a face.
		// This is O(N) instead of O(N * OCCT_topology_overhead).

		Handle(Poly_Triangulation) poly = new Poly_Triangulation(num_verts, num_tris, false);

		// Set vertices
		for(int i = 0; i < num_verts; i++) {
			poly->SetNode(i + 1, gp_Pnt(out_verts[i*3], out_verts[i*3+1], out_verts[i*3+2]));
		}

		// Set triangles (1-based indices, reversed winding for OCCT convention)
		for(int t = 0; t < num_tris; t++) {
			poly->SetTriangle(t + 1, Poly_Triangle(
				out_indices[t*3 + 0] + 1,
				out_indices[t*3 + 2] + 1,
				out_indices[t*3 + 1] + 1));
		}

		// Create a face with this triangulation
		// We use a dummy planar surface spanning the bounding box
		BRep_Builder builder;
		TopoDS_Face face;
		builder.MakeFace(face);
		builder.UpdateFace(face, poly);

		// Build shell → solid
		TopoDS_Shell shell;
		builder.MakeShell(shell);
		builder.Add(shell, face);

		TopoDS_Solid solid;
		builder.MakeSolid(solid);
		builder.Add(solid, shell);

		return toShape(solid);

	} catch(...) {
		return nullptr;
	}
}

// ---- Mesh connected component cleanup ----

Shape ccadcpp_mesh_clean(Shape s, double min_volume_fraction) {
	try {
		if(!s) return nullptr;
		const TopoDS_Shape &shape = fromShape(s);

		// Collect all triangulation into a single vertex/index buffer
		std::vector<double> verts;
		std::vector<int> indices;

		for(TopExp_Explorer ex(shape, TopAbs_FACE); ex.More(); ex.Next()) {
			TopLoc_Location loc;
			Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(
				TopoDS::Face(ex.Current()), loc);
			if(tri.IsNull()) continue;

			int base = (int)(verts.size() / 3);
			for(int i = 1; i <= tri->NbNodes(); i++) {
				gp_Pnt p = tri->Node(i).Transformed(loc);
				verts.push_back(p.X());
				verts.push_back(p.Y());
				verts.push_back(p.Z());
			}
			for(int i = 1; i <= tri->NbTriangles(); i++) {
				int n1, n2, n3;
				tri->Triangle(i).Get(n1, n2, n3);
				indices.push_back(base + n1 - 1);
				indices.push_back(base + n2 - 1);
				indices.push_back(base + n3 - 1);
			}
		}

		int nv = (int)(verts.size() / 3);
		int nt = (int)(indices.size() / 3);
		if(nt == 0) return nullptr;

		// Union-Find for connected components
		std::vector<int> parent(nv);
		for(int i = 0; i < nv; i++) parent[i] = i;

		std::function<int(int)> find = [&](int x) -> int {
			while(parent[x] != x) {
				parent[x] = parent[parent[x]];
				x = parent[x];
			}
			return x;
		};

		for(int t = 0; t < nt; t++) {
			int a = find(indices[t*3]);
			int b = find(indices[t*3+1]);
			int c = find(indices[t*3+2]);
			if(a != b) parent[a] = b;
			if(find(c) != find(b)) parent[find(c)] = find(b);
		}

		// Assign component IDs
		std::unordered_map<int, int> root_to_comp;
		int num_components = 0;
		std::vector<int> vert_comp(nv);
		for(int i = 0; i < nv; i++) {
			int r = find(i);
			auto it = root_to_comp.find(r);
			if(it == root_to_comp.end()) {
				root_to_comp[r] = num_components;
				vert_comp[i] = num_components++;
			} else {
				vert_comp[i] = it->second;
			}
		}

		// Compute signed volume per component (divergence theorem)
		std::vector<double> comp_vol(num_components, 0.0);
		for(int t = 0; t < nt; t++) {
			int i0 = indices[t*3], i1 = indices[t*3+1], i2 = indices[t*3+2];
			int comp = vert_comp[i0];
			double v0x = verts[i0*3], v0y = verts[i0*3+1], v0z = verts[i0*3+2];
			double v1x = verts[i1*3], v1y = verts[i1*3+1], v1z = verts[i1*3+2];
			double v2x = verts[i2*3], v2y = verts[i2*3+1], v2z = verts[i2*3+2];
			double cx = v1y * v2z - v1z * v2y;
			double cy = v1z * v2x - v1x * v2z;
			double cz = v1x * v2y - v1y * v2x;
			comp_vol[comp] += v0x * cx + v0y * cy + v0z * cz;
		}

		double total_vol = 0.0;
		for(int c = 0; c < num_components; c++) {
			comp_vol[c] = std::fabs(comp_vol[c]) / 6.0;
			total_vol += comp_vol[c];
		}

		double threshold = total_vol * min_volume_fraction;

		std::vector<bool> keep(num_components);
		int kept = 0;
		for(int c = 0; c < num_components; c++) {
			keep[c] = (comp_vol[c] >= threshold);
			if(keep[c]) kept++;
		}

		if(kept == num_components) {
			return toShape(shape);
		}
		if(kept == 0) return nullptr;

		// Remap vertices and build new mesh with only kept components
		std::vector<int> vert_remap(nv, -1);
		std::vector<double> new_verts;
		int new_nv = 0;
		for(int i = 0; i < nv; i++) {
			if(keep[vert_comp[i]]) {
				vert_remap[i] = new_nv++;
				new_verts.push_back(verts[i*3]);
				new_verts.push_back(verts[i*3+1]);
				new_verts.push_back(verts[i*3+2]);
			}
		}

		std::vector<int> new_indices;
		for(int t = 0; t < nt; t++) {
			int i0 = indices[t*3], i1 = indices[t*3+1], i2 = indices[t*3+2];
			if(keep[vert_comp[i0]]) {
				new_indices.push_back(vert_remap[i0]);
				new_indices.push_back(vert_remap[i1]);
				new_indices.push_back(vert_remap[i2]);
			}
		}

		int new_nt = (int)(new_indices.size() / 3);

		Handle(Poly_Triangulation) poly = new Poly_Triangulation(new_nv, new_nt, false);
		for(int i = 0; i < new_nv; i++) {
			poly->SetNode(i + 1, gp_Pnt(new_verts[i*3], new_verts[i*3+1], new_verts[i*3+2]));
		}
		for(int t = 0; t < new_nt; t++) {
			poly->SetTriangle(t + 1, Poly_Triangle(
				new_indices[t*3] + 1, new_indices[t*3+1] + 1, new_indices[t*3+2] + 1));
		}

		BRep_Builder builder;
		TopoDS_Face face;
		builder.MakeFace(face);
		builder.UpdateFace(face, poly);

		TopoDS_Shell shell;
		builder.MakeShell(shell);
		builder.Add(shell, face);

		TopoDS_Solid solid;
		builder.MakeSolid(solid);
		builder.Add(solid, shell);

		return toShape(solid);

	} catch(...) {
		return nullptr;
	}
}
