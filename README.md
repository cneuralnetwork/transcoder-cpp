# Video Transcoder

A portable CLI video transcoder built with C++ that uses FFmpeg libraries for high-performance video processing. Features automatic fallback to external FFmpeg binary when libraries are unavailable.

## Features

- Dual Implementation: Native FFmpeg library integration with external binary fallback
- Quality Metrics: Automatic PSNR and SSIM calculation for quality assurance
- JSON Reporting: Structured output with transcoding statistics and quality metrics
- Cross-Platform: Portable C++17 implementation tested on Linux
- Production Ready: Robust error handling and comprehensive testing

## Dependencies

### Required
- CMake 3.16+
- C++17 compatible compiler (GCC 7+, Clang 6+)
- pkg-config

### Optional (for native library support)
- libavformat-dev
- libavcodec-dev
- libavutil-dev
- libswscale-dev
- libavfilter-dev
- nlohmann-json-dev (for structured JSON output)

### Fallback
- ffmpeg binary (when libraries unavailable)

## Installation

### Ubuntu/Debian
```bash
# Install dependencies
sudo apt update
sudo apt install cmake build-essential pkg-config \
    libavformat-dev libavcodec-dev libavutil-dev \
    libswscale-dev libavfilter-dev nlohmann-json3-dev

# Build
mkdir build && cd build
cmake ..
make -j$(nproc)
```

### Fedora/RHEL
```bash
# Install dependencies
sudo dnf install cmake gcc-c++ pkgconfig \
    ffmpeg-devel nlohmann-json-devel

# Build
mkdir build && cd build
cmake ..
make -j$(nproc)
```

### Without FFmpeg Libraries (Fallback Mode)
```bash
# Install only basic dependencies + ffmpeg binary
sudo apt install cmake build-essential ffmpeg  # Ubuntu
# or
sudo dnf install cmake gcc-c++ ffmpeg         # Fedora

# Build (will automatically use fallback mode)
mkdir build && cd build
cmake ..
make -j$(nproc)
```

## Usage

### Building the Project

```bash
# Create build directory and configure
mkdir -p build && cd build
cmake ..

# Compile the project
make -j$(nproc)

# The executable will be created as: build/transcoder
```

### Basic Usage

```bash
# Display help and available options
./transcoder --help

# Basic transcoding (note: use available codecs on your system)
./transcoder -i input.mp4 -o output.mkv

# Check available video encoders on your system
ffmpeg -encoders | grep "^ V"
```

### Codec Compatibility

The transcoder defaults to libx264, but many systems may not have this encoder available. Common alternatives include:

```bash
# Using OpenH264 (widely available)
./transcoder -i input.mkv -o output.mp4 -c:v libopenh264

# Using hardware acceleration (if supported)
./transcoder -i input.mkv -o output.mp4 -c:v h264_vaapi

# Using MPEG-4 encoder
./transcoder -i input.mkv -o output.mp4 -c:v mpeg4

# Using VP9 for WebM format
./transcoder -i input.mkv -o output.webm -c:v libvpx_vp9 -c:a libopus
```

### Advanced Examples

```bash
# Specify codec and quality
./transcoder -i input.avi -o output.mp4 -c:v libopenh264 -crf 23

# With quality metrics and JSON report
./transcoder -i input.mov -o output.mp4 -c:v libopenh264 \
    --quality-metrics --json-report report.json

# Custom bitrate and verbose output
./transcoder -i input.mkv -o output.mp4 -c:v libopenh264 \
    -b:v 2000k -b:a 192k --verbose

# Fast encoding with preset
./transcoder -i input.mp4 -o output.mp4 -c:v libopenh264 \
    --preset ultrafast
```

### Command Line Options

- `-i, --input <file>`: Input video file (required)
- `-o, --output <file>`: Output video file (required)  
- `-c:v, --video-codec <codec>`: Video codec (default: libx264, use libopenh264 if libx264 unavailable)
- `-c:a, --audio-codec <codec>`: Audio codec (default: aac)
- `-crf <value>`: Constant Rate Factor for quality (default: 23, lower = better quality)
- `-b:v <bitrate>`: Video bitrate (e.g., 1000k, 2000k)
- `-b:a <bitrate>`: Audio bitrate (e.g., 128k, 192k)
- `--quality-metrics`: Calculate PSNR and SSIM quality metrics
- `--json-report <file>`: Output detailed JSON report
- `--preset <preset>`: Encoding preset (ultrafast, fast, medium, slow, etc.)
- `-v, --verbose`: Verbose output showing encoding progress
- `--help`: Show help message

### Troubleshooting

If you encounter "Unknown encoder" errors:

1. Check available encoders: `ffmpeg -encoders | grep "^ V"`
2. Use an available codec instead of the default libx264:
   - Try `libopenh264` for H.264 encoding
   - Try `mpeg4` for MPEG-4 encoding
   - Try `libvpx_vp9` for WebM/VP9 encoding

Example error fix:
```bash
# If this fails with "Unknown encoder 'libx264'"
./transcoder -i input.mkv -o output.mp4

# Use this instead
./transcoder -i input.mkv -o output.mp4 -c:v libopenh264
```

## Example JSON Report

```json
{
  "transcoding": {
    "input_file": "input.mp4",
    "output_file": "output.mkv",
    "status": "success",
    "duration_seconds": 45.2,
    "start_time": "2024-01-15T10:30:00Z",
    "end_time": "2024-01-15T10:30:45Z"
  },
  "input_info": {
    "duration": 120.5,
    "video_codec": "h264",
    "audio_codec": "aac",
    "resolution": "1920x1080",
    "frame_rate": 29.97,
    "bitrate": 2500000
  },
  "output_info": {
    "video_codec": "libx264",
    "audio_codec": "aac", 
    "resolution": "1920x1080",
    "frame_rate": 29.97,
    "bitrate": 1800000,
    "file_size": 27234567
  },
  "quality_metrics": {
    "psnr": 42.3,
    "ssim": 0.98
  },
  "performance": {
    "encoding_speed": "2.67x",
    "cpu_usage_avg": 85.4,
    "memory_peak_mb": 256
  }
}
```

## Testing

Run the test suite:
```bash
# From build directory
make test

# Or run tests manually
../tests/run_tests.sh
```

### Test Scenarios

1. Basic Transcoding: H.264 to H.265 conversion
2. Format Conversion: MP4 to WebM with quality metrics
3. Fallback Testing: Verify external ffmpeg binary usage

## Architecture

- main.cpp: CLI argument parsing and orchestration
- transcoder.cpp: Core transcoding logic with FFmpeg integration
- quality_metrics.cpp: PSNR and SSIM calculation
- json_reporter.cpp: Structured output generation

## Building from Source

```bash
git clone <repository-url>
cd transcoder
mkdir build && cd build
cmake ..
make -j$(nproc)
```

## Contributing

1. Follow C++17 standards
2. Maintain cross-platform compatibility  
3. Add tests for new features
4. Update documentation

## License

MIT License - see LICENSE file for details 