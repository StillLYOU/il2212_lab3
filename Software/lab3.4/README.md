# Lab 3.4 - Dual-Core Image Processing

## Overview
This lab implements a dual-core version of the image processing pipeline from Lab 3.3, utilizing both processor cores of the RP2350 to minimize execution time.

## Implementation Strategy

### Partitioning Approach
The implementation uses **row-based partitioning** to efficiently distribute work between the two cores:

- **Core 0**: Processes the top half of the image (rows 0 to resized_height/2)
- **Core 1**: Processes the bottom half of the image (rows resized_height/2 to resized_height)

### Why Row-Based Partitioning?

1. **Minimal Synchronization**: Each core works independently on its assigned rows with no inter-core dependencies during processing
2. **Load Balance**: Splitting at the midpoint ensures both cores process approximately equal amounts of data
3. **Cache Efficiency**: Sequential row processing maintains good spatial locality
4. **Simple Output Merging**: Results can be concatenated directly into the output buffer

### Architecture

```
Input Image (64x64)
        |
        v
   [Split Rows]
        |
        +------------------+
        |                  |
    Core 0              Core 1
  (Rows 0-15)        (Rows 16-31)
        |                  |
   [Pipeline]         [Pipeline]
   Resize->Gray       Resize->Gray
   ->ASCII            ->ASCII
        |                  |
        +------------------+
                |
           [Merge Output]
                |
         ASCII Art (32x32)
```

### Memory Organization

Each core has its own dedicated buffers to avoid contention:
- Core 0: `buf_rgb_core0`, `buf_resized_core0`, `buf_gray_core0`, `buf_ascii_core0`
- Core 1: `buf_rgb_core1`, `buf_resized_core1`, `buf_gray_core1`, `buf_ascii_core1`

Shared resources:
- `output_buffer`: Final ASCII output (protected by mutex during merge)
- `processing_mutex`: Synchronization for output buffer access

## Performance Comparison

### Expected Results

| Metric | Lab 3.3 (Single-Core) | Lab 3.4 (Dual-Core) | Improvement |
|--------|----------------------|---------------------|-------------|
| Execution Time | ~X ms | ~X/2 ms | ~2x faster |
| Throughput | Y pixels/ms | ~2Y pixels/ms | ~2x higher |
| Memory Usage | ~768 bytes | ~1536 bytes | 2x (doubled buffers) |

### Theoretical Speedup

With ideal parallelization:
- **Speedup = 1 / (Serial Fraction + Parallel Fraction / N)**
- Since the processing pipeline is fully parallelizable (no serial bottleneck), we expect close to 2x speedup

### Actual Speedup Factors

Real-world speedup may be slightly less than 2x due to:
1. **Synchronization overhead**: Mutex operations and core startup
2. **Memory bandwidth**: Both cores accessing shared memory (image data)
3. **Cache contention**: L1 cache is per-core, but L2 may have contention

## Building and Running

### Build Instructions
```bash
cd /root/document/code/lab2/ES-Lab-Kit/Software/lab3.4
mkdir -p build
cd build
cmake ..
make
```

### Flash to Device
```bash
# Copy the .uf2 file to the Pico in bootloader mode
cp Lab3_4_Dual_Core.uf2 /path/to/RPI-RP2/
```

### Monitor Output
```bash
# Connect to UART (default: 115200 baud)
minicom -D /dev/ttyACM0 -b 115200
```

## Evaluation Metrics

The program outputs:
1. **Execution Time**: Total time from start to completion (in ms and seconds)
2. **Throughput**: Pixels processed per millisecond
3. **Memory Usage**: Breakdown of buffer allocations per core

## Discussion Points

### Advantages of Dual-Core Implementation
- Nearly 2x performance improvement for compute-intensive tasks
- Efficient utilization of available hardware resources
- Scalable approach (could extend to more complex pipelines)

### Trade-offs
- Increased memory footprint (doubled buffers)
- Added complexity in synchronization
- Slightly more complex debugging

### Alternative Partitioning Strategies Considered

1. **Column-based**: Would require more complex indexing and worse cache locality
2. **Block-based**: More complex load balancing, better for irregular workloads
3. **Pipeline-stage**: Each core handles different pipeline stages - rejected due to uneven stage complexity

## Optimization Opportunities

Future improvements could include:
- Using DMA for memory transfers
- Implementing lock-free synchronization
- Using SIMD instructions for pixel operations
- Dynamic load balancing for non-uniform images
