#include <iostream>
#include <string>
#include <vector>
#include <chrono>
#include <iomanip>
#include <sstream>

#include "../include/transcoder.h"
#include "../include/json_reporter.h"

using namespace transcoder;

void printUsage(const char* program_name) {
    std::cout << "Video Transcoder v1.0.0\n";
    std::cout << "Usage: " << program_name << " [OPTIONS]\n\n";
    std::cout << "Required:\n";
    std::cout << "  -i, --input <file>        Input video file\n";
    std::cout << "  -o, --output <file>       Output video file\n\n";
    std::cout << "Optional:\n";
    std::cout << "  -c:v, --video-codec <codec>  Video codec (default: libx264)\n";
    std::cout << "  -c:a, --audio-codec <codec>  Audio codec (default: aac)\n";
    std::cout << "  -crf <value>              Constant Rate Factor (default: 23)\n";
    std::cout << "  -b:v <bitrate>            Video bitrate (e.g., 1000k)\n";
    std::cout << "  -b:a <bitrate>            Audio bitrate (e.g., 128k)\n";
    std::cout << "  --preset <preset>         Encoding preset (default: medium)\n";
    std::cout << "  --quality-metrics         Calculate PSNR and SSIM\n";
    std::cout << "  --json-report <file>      Output JSON report\n";
    std::cout << "  -v, --verbose             Verbose output\n";
    std::cout << "  --help                    Show this help message\n\n";
    std::cout << "Examples:\n";
    std::cout << "  " << program_name << " -i input.mp4 -o output.mkv\n";
    std::cout << "  " << program_name << " -i input.avi -o output.mp4 -c:v libx264 -crf 23\n";
    std::cout << "  " << program_name << " -i input.mov -o output.webm --quality-metrics --json-report report.json\n";
}

TranscodingOptions parseArguments(int argc, char* argv[]) {
    TranscodingOptions options;
    
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        
        if (arg == "--help") {
            printUsage(argv[0]);
            exit(0);
        }
        else if ((arg == "-i" || arg == "--input") && i + 1 < argc) {
            options.input_file = argv[++i];
        }
        else if ((arg == "-o" || arg == "--output") && i + 1 < argc) {
            options.output_file = argv[++i];
        }
        else if ((arg == "-c:v" || arg == "--video-codec") && i + 1 < argc) {
            options.video_codec = argv[++i];
        }
        else if ((arg == "-c:a" || arg == "--audio-codec") && i + 1 < argc) {
            options.audio_codec = argv[++i];
        }
        else if (arg == "-crf" && i + 1 < argc) {
            options.crf = std::stoi(argv[++i]);
        }
        else if (arg == "-b:v" && i + 1 < argc) {
            options.video_bitrate = argv[++i];
        }
        else if (arg == "-b:a" && i + 1 < argc) {
            options.audio_bitrate = argv[++i];
        }
        else if (arg == "--preset" && i + 1 < argc) {
            options.preset = argv[++i];
        }
        else if (arg == "--quality-metrics") {
            options.calculate_quality_metrics = true;
        }
        else if (arg == "--json-report" && i + 1 < argc) {
            options.json_report_file = argv[++i];
        }
        else if (arg == "-v" || arg == "--verbose") {
            options.verbose = true;
        }
        else {
            std::cerr << "Unknown option: " << arg << std::endl;
            printUsage(argv[0]);
            exit(1);
        }
    }
    
    return options;
}

bool validateOptions(const TranscodingOptions& options) {
    if (options.input_file.empty()) {
        std::cerr << "Error: Input file is required (-i/--input)" << std::endl;
        return false;
    }
    
    if (options.output_file.empty()) {
        std::cerr << "Error: Output file is required (-o/--output)" << std::endl;
        return false;
    }
    
    if (options.crf < 0 || options.crf > 51) {
        std::cerr << "Error: CRF value must be between 0 and 51" << std::endl;
        return false;
    }
    
    return true;
}

std::string getCurrentTimestamp() {
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;
    
    std::stringstream ss;
    ss << std::put_time(std::gmtime(&time_t), "%Y-%m-%dT%H:%M:%S");
    ss << '.' << std::setfill('0') << std::setw(3) << ms.count() << 'Z';
    return ss.str();
}

int main(int argc, char* argv[]) {
    // Check for help or no arguments
    if (argc == 1) {
        printUsage(argv[0]);
        return 1;
    }
    
    // Parse command line arguments
    TranscodingOptions options = parseArguments(argc, argv);
    
    // Validate options
    if (!validateOptions(options)) {
        return 1;
    }
    
    // Display configuration
    std::cout << "Video Transcoder v1.0.0\n";
    std::cout << "========================\n";
    std::cout << "Input:  " << options.input_file << "\n";
    std::cout << "Output: " << options.output_file << "\n";
    
    // Check FFmpeg availability
    if (Transcoder::hasFFmpegLibraries()) {
        std::cout << "Using FFmpeg libraries for transcoding\n";
    } else {
        std::cout << "FFmpeg libraries not available - using external binary fallback\n";
    }
    
    if (options.verbose) {
        std::cout << "Video codec: " << options.video_codec << "\n";
        std::cout << "Audio codec: " << options.audio_codec << "\n";
        std::cout << "CRF: " << options.crf << "\n";
        std::cout << "Preset: " << options.preset << "\n";
        if (!options.video_bitrate.empty()) {
            std::cout << "Video bitrate: " << options.video_bitrate << "\n";
        }
        if (!options.audio_bitrate.empty()) {
            std::cout << "Audio bitrate: " << options.audio_bitrate << "\n";
        }
        if (options.calculate_quality_metrics) {
            std::cout << "Quality metrics: enabled\n";
        }
        if (!options.json_report_file.empty()) {
            std::cout << "JSON report: " << options.json_report_file << "\n";
        }
    }
    
    std::cout << "\nStarting transcoding...\n";
    
    // Record start time
    std::string start_time = getCurrentTimestamp();
    auto transcoding_start = std::chrono::steady_clock::now();
    
    // Perform transcoding
    Transcoder transcoder;
    bool success = transcoder.transcode(options);
    
    // Record end time
    auto transcoding_end = std::chrono::steady_clock::now();
    std::string end_time = getCurrentTimestamp();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
        transcoding_end - transcoding_start);
    
    // Display results
    if (success) {
        std::cout << "\nTranscoding completed successfully!\n";
        std::cout << "Duration: " << duration.count() / 1000.0 << " seconds\n";
        
        if (options.calculate_quality_metrics) {
            const auto& metrics = transcoder.getQualityMetrics();
            std::cout << "Quality Metrics:\n";
            std::cout << "  PSNR: " << std::fixed << std::setprecision(2) 
                      << metrics.psnr << " dB\n";
            std::cout << "  SSIM: " << std::fixed << std::setprecision(4) 
                      << metrics.ssim << "\n";
        }
        
        // Generate JSON report if requested
        if (!options.json_report_file.empty()) {
            std::string json_report = JsonReporter::generateReport(
                options,
                transcoder.getInputInfo(),
                transcoder.getOutputInfo(),
                transcoder.getQualityMetrics(),
                transcoder.getPerformanceMetrics(),
                success,
                start_time,
                end_time
            );
            
            if (JsonReporter::writeReportToFile(json_report, options.json_report_file)) {
                std::cout << "JSON report written to: " << options.json_report_file << "\n";
            } else {
                std::cerr << "Warning: Failed to write JSON report\n";
            }
        }
    } else {
        std::cerr << "Transcoding failed!\n";
        return 1;
    }
    
    return 0;
} 