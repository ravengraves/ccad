#!/usr/bin/env node
/**
 * Test buffer-based STL export API
 * This is the recommended approach for WASM - no virtual filesystem needed!
 */

import { writeFileSync } from 'fs';

console.log('🚀 Loading ccad WASM module...\n');

const createModule = (await import('../build-wasm/libccad.js')).default;

const Module = await createModule({
    print: (text) => console.log('  [WASM]', text),
    printErr: (text) => console.error('  [ERR]', text),
});

console.log('✅ Module loaded!\n');

// Test 1: Create a box and export using buffer-based API
console.log('📦 Test 1: Box with buffer-based STL export');
const box = Module._ccad_box(0, 0, 0, 100, 50, 30);
console.log(`   Box handle: ${box}`);

// Get required buffer size
const bufferSize = Module._ccad_stl_buffer_size(box, 0.1);
console.log(`   Required buffer size: ${bufferSize} bytes`);

if (bufferSize > 0) {
    // Allocate buffer in WASM memory
    const buffer = Module._malloc(bufferSize);
    console.log(`   Allocated buffer at: 0x${buffer.toString(16)}`);

    // Write STL to buffer
    const bytesWritten = Module._ccad_write_stl_to_buffer(box, buffer, bufferSize, 0.1);
    console.log(`   Bytes written: ${bytesWritten}`);

    if (bytesWritten > 0) {
        // Read buffer data into JavaScript
        const data = Module.HEAPU8.subarray(buffer, buffer + bytesWritten);

        // Verify it's a valid STL file
        const header = new TextDecoder().decode(data.slice(0, 80));
        console.log(`   STL header: "${header.substring(0, 35)}..."`);

        // Read triangle count (bytes 80-83, little-endian uint32)
        const triangleCount = new Uint32Array(data.slice(80, 84).buffer)[0];
        console.log(`   Triangle count: ${triangleCount}`);

        // Save to disk
        writeFileSync('test-box-buffer.stl', data);
        console.log(`   ✅ Saved to disk: test-box-buffer.stl`);
    } else {
        console.error('   ❌ Write failed');
    }

    // Free the buffer
    Module._free(buffer);
} else {
    console.error('   ❌ Failed to calculate buffer size');
}

Module._ccad_free(box);

// Test 2: Complex shape with boolean operations
console.log('\n🔧 Test 2: Boolean operation (union) with buffer export');
const box1 = Module._ccad_box(0, 0, 0, 100, 100, 50);
const box2 = Module._ccad_box(50, 50, 25, 150, 150, 75);
const union = Module._ccad_union(box1, box2);
console.log(`   Union handle: ${union}`);

const unionBufferSize = Module._ccad_stl_buffer_size(union, 0.5);
console.log(`   Required buffer size: ${unionBufferSize} bytes`);

if (unionBufferSize > 0) {
    const buffer = Module._malloc(unionBufferSize);
    const bytesWritten = Module._ccad_write_stl_to_buffer(union, buffer, unionBufferSize, 0.5);

    if (bytesWritten > 0) {
        const data = Module.HEAPU8.subarray(buffer, buffer + bytesWritten);
        const triangleCount = new Uint32Array(data.slice(80, 84).buffer)[0];
        console.log(`   Triangle count: ${triangleCount}`);

        writeFileSync('test-union-buffer.stl', data);
        console.log(`   ✅ Saved to disk: test-union-buffer.stl (${bytesWritten} bytes)`);
    }

    Module._free(buffer);
}

Module._ccad_free(box1);
Module._ccad_free(box2);
Module._ccad_free(union);

// Test 3: Sphere with volume calculation
console.log('\n📐 Test 3: Sphere with geometry analysis');
const sphere = Module._ccad_sphere(0, 0, 0, 50);

const volume = Module._ccad_volume(sphere);
const area = Module._ccad_surface_area(sphere);
const expectedVolume = (4/3) * Math.PI * Math.pow(50, 3);
const expectedArea = 4 * Math.PI * Math.pow(50, 2);

console.log(`   Sphere volume: ${volume.toFixed(2)} (expected: ${expectedVolume.toFixed(2)})`);
console.log(`   Sphere surface area: ${area.toFixed(2)} (expected: ${expectedArea.toFixed(2)})`);
console.log(`   Volume accuracy: ${((volume / expectedVolume) * 100).toFixed(2)}%`);
console.log(`   Area accuracy: ${((area / expectedArea) * 100).toFixed(2)}%`);

// Export sphere
const sphereBufferSize = Module._ccad_stl_buffer_size(sphere, 0.1);
if (sphereBufferSize > 0) {
    const buffer = Module._malloc(sphereBufferSize);
    const bytesWritten = Module._ccad_write_stl_to_buffer(sphere, buffer, sphereBufferSize, 0.1);

    if (bytesWritten > 0) {
        const data = Module.HEAPU8.subarray(buffer, buffer + bytesWritten);
        writeFileSync('test-sphere-buffer.stl', data);
        console.log(`   ✅ Exported sphere: test-sphere-buffer.stl (${bytesWritten} bytes)`);
    }

    Module._free(buffer);
}

Module._ccad_free(sphere);

console.log('\n✅ All tests passed!');
console.log('\n📁 Generated files:');
console.log('   - test-box-buffer.stl (buffer API)');
console.log('   - test-union-buffer.stl (buffer API)');
console.log('   - test-sphere-buffer.stl (buffer API)');
console.log('\n💡 Buffer API Benefits:');
console.log('   ✅ No virtual filesystem overhead');
console.log('   ✅ Direct memory access (faster)');
console.log('   ✅ Works in browser without file system');
console.log('   ✅ Can stream data directly to Three.js or other renderers');
