# ccad WebAssembly

This directory contains all WebAssembly-specific files for ccad.

## Files

```
wasm/
├── README.md       # This file
├── build.sh        # WASM linker script
├── exports.txt     # List of exported C functions
├── test.mjs        # Node.js test (buffer-based API)
└── test.html       # Browser test
```

## Build Output

WASM build artifacts are generated in `../build-wasm/`:

```
build-wasm/
├── ccad.o          # Compiled ccad.cpp
├── ccad_c.o        # Compiled ccad_c.cpp
├── libccad.js      # JavaScript loader (187 KB)
└── libccad.wasm    # WebAssembly binary (17 MB)
```

## Building

### Prerequisites

```bash
# Install Emscripten
git clone https://github.com/emscripten-core/emsdk.git ~/emsdk
cd ~/emsdk
./emsdk install latest
./emsdk activate latest

# Activate (required for each shell session)
source ~/emsdk/emsdk_env.sh
```

### First Build

```bash
# From ccad/ directory
make deps-wasm   # Build OCCT for WASM (~30 min, once)
make wasm        # Build ccad WASM (~2 min)
```

### Quick Rebuild

After modifying ccad source code:

```bash
make wasm-quick  # Only recompile ccad (~2 min)
```

## Testing

### Node.js Test

```bash
make check-wasm
# or
node wasm/test.mjs
```

Tests:
- Shape creation (box, sphere, union)
- Boolean operations
- Geometry analysis (volume, surface area)
- Buffer-based STL export

### Browser Test

```bash
# Start a local server
python3 -m http.server 8000

# Open browser to:
# http://localhost:8000/wasm/test.html
```

## Usage Examples

### Node.js

```javascript
import createCCADModule from '../build-wasm/libccad.js';

const Module = await createCCADModule();

// Create shapes
const box = Module._ccad_box(0, 0, 0, 100, 50, 30);
const sphere = Module._ccad_sphere(50, 25, 15, 20);

// Boolean operation
const union = Module._ccad_union(box, sphere);

// Buffer-based STL export (recommended for WASM)
const size = Module._ccad_stl_buffer_size(union, 0.1);
const buffer = Module._malloc(size);
const bytes = Module._ccad_write_stl_to_buffer(union, buffer, size, 0.1);

// Get binary data
const stlData = Module.HEAPU8.subarray(buffer, buffer + bytes);

// Save to file or use with Three.js
import fs from 'fs';
fs.writeFileSync('output.stl', stlData);

// Cleanup
Module._free(buffer);
Module._ccad_free(box);
Module._ccad_free(sphere);
Module._ccad_free(union);
```

### Browser with Three.js

```html
<script type="module">
import createCCADModule from '../build-wasm/libccad.js';
import * as THREE from 'https://cdn.jsdelivr.net/npm/three@0.160.0/build/three.module.js';
import { STLLoader } from 'https://cdn.jsdelivr.net/npm/three@0.160.0/examples/jsm/loaders/STLLoader.js';

const Module = await createCCADModule();

// Create geometry
const sphere = Module._ccad_sphere(0, 0, 0, 50);

// Export to buffer
const size = Module._ccad_stl_buffer_size(sphere, 0.1);
const buffer = Module._malloc(size);
const bytes = Module._ccad_write_stl_to_buffer(sphere, buffer, size, 0.1);
const stlData = Module.HEAPU8.slice(buffer, buffer + bytes);

// Load into Three.js
const loader = new STLLoader();
const geometry = loader.parse(stlData.buffer);
const material = new THREE.MeshPhongMaterial({ color: 0x0088ff });
const mesh = new THREE.Mesh(geometry, material);
scene.add(mesh);

// Cleanup
Module._free(buffer);
Module._ccad_free(sphere);
</script>
```

## Exported Functions

See `exports.txt` for the complete list of exported functions (34 functions).

Main categories:
- Shape creation (box, sphere, circle, rectangle, etc.)
- Transformations (translate, rotate, scale, mirror)
- Boolean operations (union, difference)
- Extrusion (extrude, sweep, revolve, loft)
- Analysis (volume, surface_area, centroid, inertia)
- File export (write_step, write_stl, write_iges, write_obj)
- Buffer export (stl_buffer_size, write_stl_to_buffer)

## Build Details

The `build.sh` script:
1. Links pre-compiled ccad object files
2. Links against 29 OCCT static libraries (~180 MB)
3. Generates optimized WASM with:
   - Size optimization (`-Os`)
   - Link-time optimization (`-flto`)
   - Memory growth enabled (128 MB → 2 GB)
   - Filesystem support (MEMFS)
   - ES6 module output

## Performance

### Build Times
- OCCT for WASM: ~30 min (once)
- ccad WASM: ~2 min
- Quick rebuild: ~2 min

### Output Sizes
- `libccad.wasm`: 17 MB (size-optimized)
- `libccad.js`: 187 KB
- Gzipped: ~5-6 MB (recommended for web)

### Runtime Performance
- Shape creation: <1ms per primitive
- Boolean operations: 10-100ms depending on complexity
- STL export (buffer): 5-50ms depending on mesh resolution
- Memory usage: ~50-200 MB typical workload

## Tips

### Reduce WASM Size
Already using `-Os` for size optimization. For even smaller builds:
- Use `-Oz` (more aggressive, ~10% smaller, slightly slower)
- Strip debug symbols (already done)
- Use wasm-opt for post-processing

### Memory Management
```javascript
// Always free WASM allocations
const buffer = Module._malloc(size);
// ... use buffer
Module._free(buffer);  // ← Don't forget!

// Always free shapes
const shape = Module._ccad_box(...);
// ... use shape
Module._ccad_free(shape);  // ← Don't forget!
```

### Buffer vs File API

**Buffer API (recommended for WASM):**
```javascript
// Faster, no filesystem overhead
const size = Module._ccad_stl_buffer_size(shape, 0.1);
const buf = Module._malloc(size);
Module._ccad_write_stl_to_buffer(shape, buf, size, 0.1);
const data = Module.HEAPU8.subarray(buf, buf + size);
```

**File API (uses MEMFS virtual filesystem):**
```javascript
// Slower, requires filesystem cleanup
const filenamePtr = Module.allocateUTF8('output.stl');
Module._ccad_write_stl(shape, filenamePtr, 10, 0.1);
const data = Module.FS.readFile('output.stl');
Module.FS.unlink('output.stl');
Module._free(filenamePtr);
```

## Troubleshooting

### "Module not found"
Make sure you're importing from the correct path:
```javascript
// From wasm/ directory:
import createCCADModule from '../build-wasm/libccad.js';

// From ccad/ directory:
import createCCADModule from './build-wasm/libccad.js';
```

### "Function not found"
Check `exports.txt` - function must be listed there. Remember to prefix with `_`:
```javascript
Module._ccad_box(...)  // ✅ Correct (underscore prefix)
Module.ccad_box(...)   // ❌ Wrong
```

### Memory leaks
Always free allocations:
```javascript
// Shapes
const shape = Module._ccad_box(...);
Module._ccad_free(shape);  // ← Required

// Buffers
const buf = Module._malloc(1000);
Module._free(buf);  // ← Required
```

## See Also

- [../README.md](../README.md) - Main ccad documentation
- [../docs/EMSCRIPTEN_FILE_HANDLING.md](../docs/EMSCRIPTEN_FILE_HANDLING.md) - File I/O strategies
- [../docs/LINKING_GUIDE.md](../docs/LINKING_GUIDE.md) - Native linking guide
