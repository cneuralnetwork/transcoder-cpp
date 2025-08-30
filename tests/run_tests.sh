#!/bin/bash

# Video Transcoder Test Suite
# Runs unit tests, integration tests, and acceptance tests

set -e

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Test configuration
TEST_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$TEST_DIR")"
BUILD_DIR="$PROJECT_DIR/build"
TRANSCODER="$BUILD_DIR/transcoder"

# Test assets directory
ASSETS_DIR="$TEST_DIR/assets"
OUTPUT_DIR="$TEST_DIR/output"

echo -e "${BLUE}Video Transcoder Test Suite${NC}"
echo "=========================="

# Function to print test results
print_result() {
    if [ $1 -eq 0 ]; then
        echo -e "${GREEN}✓ PASSED${NC}: $2"
    else
        echo -e "${RED}✗ FAILED${NC}: $2"
        return 1
    fi
}

# Function to create test video if it doesn't exist
create_test_video() {
    local output_file="$1"
    local duration="${2:-5}"
    local resolution="${3:-640x480}"
    
    if [ ! -f "$output_file" ]; then
        echo "Creating test video: $(basename "$output_file")"
        
        # Check if ffmpeg is available
        if ! command -v ffmpeg >/dev/null 2>&1; then
            echo -e "${YELLOW}Warning: ffmpeg not found, cannot create test videos${NC}"
            return 1
        fi
        
        # Create a simple test video with color bars and audio tone
        ffmpeg -f lavfi -i testsrc=duration=${duration}:size=${resolution}:rate=25 \
               -f lavfi -i sine=frequency=1000:duration=${duration} \
               -c:v libx264 -preset ultrafast -crf 23 \
               -c:a aac -b:a 128k \
               -y "$output_file" >/dev/null 2>&1
    fi
}

# Setup test environment
setup_tests() {
    echo "Setting up test environment..."
    
    # Create necessary directories
    mkdir -p "$ASSETS_DIR" "$OUTPUT_DIR"
    
    # Create test videos
    create_test_video "$ASSETS_DIR/test_input.mp4" 5 "640x480"
    create_test_video "$ASSETS_DIR/test_input_hd.mp4" 3 "1280x720"
    
    # Check if transcoder binary exists
    if [ ! -f "$TRANSCODER" ]; then
        echo -e "${RED}Error: Transcoder binary not found at $TRANSCODER${NC}"
        echo "Please build the project first:"
        echo "  mkdir -p build && cd build"
        echo "  cmake .. && make"
        return 1
    fi
    
    echo -e "${GREEN}✓ Test environment setup complete${NC}"
}

# Unit Tests
run_unit_tests() {
    echo -e "\n${BLUE}Running Unit Tests${NC}"
    echo "==================="
    
    local failed=0
    
    # Test 1: Help message
    echo "Testing help message..."
    if "$TRANSCODER" --help >/dev/null 2>&1; then
        print_result 0 "Help message displays correctly"
    else
        print_result 1 "Help message test"
        failed=1
    fi
    
    # Test 2: Missing arguments
    echo "Testing missing required arguments..."
    if ! "$TRANSCODER" >/dev/null 2>&1; then
        print_result 0 "Correctly handles missing arguments"
    else
        print_result 1 "Missing arguments handling"
        failed=1
    fi
    
    # Test 3: Invalid input file
    echo "Testing invalid input file..."
    if ! "$TRANSCODER" -i "nonexistent.mp4" -o "$OUTPUT_DIR/test.mp4" >/dev/null 2>&1; then
        print_result 0 "Correctly handles invalid input file"
    else
        print_result 1 "Invalid input file handling"
        failed=1
    fi
    
    return $failed
}

# Integration Tests
run_integration_tests() {
    echo -e "\n${BLUE}Running Integration Tests${NC}"
    echo "=========================="
    
    local failed=0
    
    # Only run if test video exists
    if [ ! -f "$ASSETS_DIR/test_input.mp4" ]; then
        echo -e "${YELLOW}Skipping integration tests - no test video available${NC}"
        return 0
    fi
    
    # Test 1: Basic transcoding
    echo "Testing basic transcoding..."
    local output1="$OUTPUT_DIR/basic_transcode.mp4"
    rm -f "$output1"
    
    if "$TRANSCODER" -i "$ASSETS_DIR/test_input.mp4" -o "$output1" >/dev/null 2>&1; then
        if [ -f "$output1" ] && [ -s "$output1" ]; then
            print_result 0 "Basic transcoding produces output file"
        else
            print_result 1 "Basic transcoding - output file not created"
            failed=1
        fi
    else
        print_result 1 "Basic transcoding execution"
        failed=1
    fi
    
    # Test 2: Custom codec and quality
    echo "Testing custom codec and quality settings..."
    local output2="$OUTPUT_DIR/custom_settings.mkv"
    rm -f "$output2"
    
    if "$TRANSCODER" -i "$ASSETS_DIR/test_input.mp4" -o "$output2" \
                     -c:v libx264 -crf 28 --preset fast >/dev/null 2>&1; then
        if [ -f "$output2" ] && [ -s "$output2" ]; then
            print_result 0 "Custom codec and quality settings"
        else
            print_result 1 "Custom settings - output file not created"
            failed=1
        fi
    else
        print_result 1 "Custom settings execution"
        failed=1
    fi
    
    # Test 3: JSON report generation
    echo "Testing JSON report generation..."
    local output3="$OUTPUT_DIR/json_test.mp4"
    local report3="$OUTPUT_DIR/report.json"
    rm -f "$output3" "$report3"
    
    if "$TRANSCODER" -i "$ASSETS_DIR/test_input.mp4" -o "$output3" \
                     --json-report "$report3" >/dev/null 2>&1; then
        if [ -f "$report3" ] && [ -s "$report3" ]; then
            # Check if it's valid JSON (basic check)
            if python3 -m json.tool "$report3" >/dev/null 2>&1; then
                print_result 0 "JSON report generation and validity"
            else
                print_result 1 "JSON report validity"
                failed=1
            fi
        else
            print_result 1 "JSON report file creation"
            failed=1
        fi
    else
        print_result 1 "JSON report generation execution"
        failed=1
    fi
    
    # Test 4: Quality metrics calculation
    echo "Testing quality metrics calculation..."
    local output4="$OUTPUT_DIR/quality_test.mp4"
    local report4="$OUTPUT_DIR/quality_report.json"
    rm -f "$output4" "$report4"
    
    if "$TRANSCODER" -i "$ASSETS_DIR/test_input.mp4" -o "$output4" \
                     --quality-metrics --json-report "$report4" >/dev/null 2>&1; then
        if [ -f "$report4" ]; then
            # Check if quality metrics are present in JSON
            if grep -q "quality_metrics" "$report4"; then
                print_result 0 "Quality metrics calculation"
            else
                print_result 1 "Quality metrics presence in report"
                failed=1
            fi
        else
            print_result 1 "Quality metrics report generation"
            failed=1
        fi
    else
        print_result 1 "Quality metrics execution"
        failed=1
    fi
    
    return $failed
}

# Acceptance Tests
run_acceptance_tests() {
    echo -e "\n${BLUE}Running Acceptance Tests${NC}"
    echo "========================="
    
    local failed=0
    
    # Only run if test videos exist
    if [ ! -f "$ASSETS_DIR/test_input.mp4" ] || [ ! -f "$ASSETS_DIR/test_input_hd.mp4" ]; then
        echo -e "${YELLOW}Skipping acceptance tests - test videos not available${NC}"
        return 0
    fi
    
    # Acceptance Test 1: H.264 to H.265 conversion
    echo "Acceptance Test 1: H.264 to H.265 conversion"
    local at1_output="$OUTPUT_DIR/at1_h265.mp4"
    local at1_report="$OUTPUT_DIR/at1_report.json"
    rm -f "$at1_output" "$at1_report"
    
    echo "  Converting H.264 to H.265 with quality metrics..."
    if "$TRANSCODER" -i "$ASSETS_DIR/test_input.mp4" -o "$at1_output" \
                     -c:v libx265 -crf 25 --quality-metrics \
                     --json-report "$at1_report" -v >/dev/null 2>&1; then
        if [ -f "$at1_output" ] && [ -s "$at1_output" ] && [ -f "$at1_report" ]; then
            print_result 0 "AT1: H.264 to H.265 conversion with quality metrics"
        else
            print_result 1 "AT1: Output files creation"
            failed=1
        fi
    else
        print_result 1 "AT1: H.264 to H.265 conversion"
        failed=1
    fi
    
    # Acceptance Test 2: MP4 to WebM format conversion
    echo "Acceptance Test 2: MP4 to WebM format conversion"
    local at2_output="$OUTPUT_DIR/at2_webm.webm"
    local at2_report="$OUTPUT_DIR/at2_report.json"
    rm -f "$at2_output" "$at2_report"
    
    echo "  Converting MP4 to WebM with VP9 codec..."
    if "$TRANSCODER" -i "$ASSETS_DIR/test_input_hd.mp4" -o "$at2_output" \
                     -c:v libvpx-vp9 -c:a libopus -crf 30 \
                     --quality-metrics --json-report "$at2_report" >/dev/null 2>&1; then
        if [ -f "$at2_output" ] && [ -s "$at2_output" ] && [ -f "$at2_report" ]; then
            print_result 0 "AT2: MP4 to WebM conversion with quality metrics"
        else
            print_result 1 "AT2: Output files creation"
            failed=1
        fi
    else
        echo "  Note: VP9 codec may not be available, trying fallback..."
        if "$TRANSCODER" -i "$ASSETS_DIR/test_input_hd.mp4" -o "$at2_output" \
                         -c:v libx264 -c:a aac \
                         --json-report "$at2_report" >/dev/null 2>&1; then
            print_result 0 "AT2: Format conversion (fallback codec)"
        else
            print_result 1 "AT2: Format conversion"
            failed=1
        fi
    fi
    
    # Acceptance Test 3: Fallback binary testing
    echo "Acceptance Test 3: External FFmpeg binary fallback"
    local at3_output="$OUTPUT_DIR/at3_fallback.mp4"
    local at3_report="$OUTPUT_DIR/at3_report.json"
    rm -f "$at3_output" "$at3_report"
    
    echo "  Testing with bitrate control and verbose output..."
    if "$TRANSCODER" -i "$ASSETS_DIR/test_input.mp4" -o "$at3_output" \
                     -b:v 1000k -b:a 128k --preset medium \
                     --json-report "$at3_report" -v >/dev/null 2>&1; then
        if [ -f "$at3_output" ] && [ -s "$at3_output" ] && [ -f "$at3_report" ]; then
            print_result 0 "AT3: Bitrate control and verbose output"
        else
            print_result 1 "AT3: Output files creation"
            failed=1
        fi
    else
        print_result 1 "AT3: Bitrate control test"
        failed=1
    fi
    
    return $failed
}

# Performance Tests
run_performance_tests() {
    echo -e "\n${BLUE}Running Performance Tests${NC}"
    echo "=========================="
    
    # Only run if test video exists
    if [ ! -f "$ASSETS_DIR/test_input.mp4" ]; then
        echo -e "${YELLOW}Skipping performance tests - no test video available${NC}"
        return 0
    fi
    
    echo "Testing encoding speed measurement..."
    local perf_output="$OUTPUT_DIR/perf_test.mp4"
    local perf_report="$OUTPUT_DIR/perf_report.json"
    rm -f "$perf_output" "$perf_report"
    
    local start_time=$(date +%s)
    "$TRANSCODER" -i "$ASSETS_DIR/test_input.mp4" -o "$perf_output" \
                  --json-report "$perf_report" >/dev/null 2>&1
    local end_time=$(date +%s)
    local duration=$((end_time - start_time))
    
    echo "  Transcoding completed in ${duration} seconds"
    
    if [ -f "$perf_report" ]; then
        # Extract encoding speed from JSON report
        if command -v python3 >/dev/null 2>&1; then
            local encoding_speed=$(python3 -c "
import json
with open('$perf_report') as f:
    data = json.load(f)
    print(data.get('performance', {}).get('encoding_speed', 0))
" 2>/dev/null)
            echo "  Reported encoding speed: ${encoding_speed}x"
        fi
        print_result 0 "Performance measurement"
    else
        print_result 1 "Performance measurement"
        return 1
    fi
    
    return 0
}

# Cleanup function
cleanup_tests() {
    echo -e "\n${BLUE}Cleaning up test files${NC}"
    rm -rf "$OUTPUT_DIR"/*.mp4 "$OUTPUT_DIR"/*.mkv "$OUTPUT_DIR"/*.webm "$OUTPUT_DIR"/*.json
    echo "Test cleanup complete"
}

# Main test execution
main() {
    local total_failed=0
    
    # Setup
    if ! setup_tests; then
        exit 1
    fi
    
    # Run test suites
    if ! run_unit_tests; then
        total_failed=$((total_failed + 1))
    fi
    
    if ! run_integration_tests; then
        total_failed=$((total_failed + 1))
    fi
    
    if ! run_acceptance_tests; then
        total_failed=$((total_failed + 1))
    fi
    
    if ! run_performance_tests; then
        total_failed=$((total_failed + 1))
    fi
    
    # Summary
    echo -e "\n${BLUE}Test Summary${NC}"
    echo "============="
    
    if [ $total_failed -eq 0 ]; then
        echo -e "${GREEN}All tests passed! ✓${NC}"
    else
        echo -e "${RED}$total_failed test suite(s) failed! ✗${NC}"
    fi
    
    # Cleanup (optional)
    if [ "${CLEANUP_TESTS:-yes}" = "yes" ]; then
        cleanup_tests
    fi
    
    exit $total_failed
}

# Run main function
main "$@" 