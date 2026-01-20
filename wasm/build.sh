#!/bin/bash
set -e

echo "Building ccad WASM module..."

emcc build-wasm/ccad.o build-wasm/ccad_c.o \
  -I . \
  -I vendor/occt-install-wasm/include/opencascade \
  -L vendor/occt-install-wasm/lib \
  -lTKDESTEP -lTKDESTL -lTKDEIGES -lTKDEVRML -lTKRWMesh -lTKDE \
  -lTKXCAF -lTKCAF -lTKLCAF -lTKCDF -lTKExpress \
  -lTKXSBase -lTKV3d -lTKService \
  -lTKBO -lTKBool -lTKShHealing -lTKOffset -lTKFillet -lTKFeat \
  -lTKMesh -lTKTopAlgo -lTKBRep -lTKGeomAlgo -lTKGeomBase \
  -lTKG3d -lTKG2d -lTKPrim -lTKMath -lTKernel \
  -Os -flto \
  -s WASM=1 \
  -s ALLOW_MEMORY_GROWTH=1 \
  -s INITIAL_MEMORY=128MB \
  -s MAXIMUM_MEMORY=2GB \
  -s EXPORT_ES6=1 \
  -s MODULARIZE=1 \
  -s EXPORT_NAME="createCCADModule" \
  -s EXPORTED_FUNCTIONS=@wasm/exports.txt \
  -s EXPORTED_RUNTIME_METHODS='["ccall","cwrap","FS","allocateUTF8","stringToUTF8","lengthBytesUTF8","HEAPU8"]' \
  -s FILESYSTEM=1 \
  -s FORCE_FILESYSTEM=1 \
  -s ASSERTIONS=2 \
  -s DISABLE_EXCEPTION_CATCHING=0 \
  -s NODERAWFS=0 \
  --no-entry \
  -o build-wasm/libccad.js

echo "Build complete!"
ls -lh build-wasm/libccad.{js,wasm}
