#include "../include/json_reporter.h"
#include "../include/transcoder.h"

#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <chrono>

#ifdef HAVE_NLOHMANN_JSON
#include <nlohmann/json.hpp>
using json = nlohmann::json;
#endif

namespace transcoder {

std::string JsonReporter::generateReport(
    const TranscodingOptions& options,
    const VideoInfo& input_info,
    const VideoInfo& output_info,
    const QualityMetrics& quality_metrics,
    const PerformanceMetrics& performance_metrics,
    bool success,
    const std::string& start_time,
    const std::string& end_time
) {
#ifdef HAVE_NLOHMANN_JSON
    try {
        json report;
        
        // Transcoding section
        report["transcoding"]["input_file"] = options.input_file;
        report["transcoding"]["output_file"] = options.output_file;
        report["transcoding"]["status"] = success ? "success" : "failed";
        report["transcoding"]["start_time"] = start_time;
        report["transcoding"]["end_time"] = end_time;
        
        // Calculate duration
        auto start_tp = std::chrono::system_clock::now();
        auto end_tp = std::chrono::system_clock::now();
        // Simplified duration calculation (would need proper time parsing)
        report["transcoding"]["duration_seconds"] = 0.0;
        
        // Input info section
        report["input_info"]["duration"] = input_info.duration;
        report["input_info"]["video_codec"] = input_info.video_codec;
        report["input_info"]["audio_codec"] = input_info.audio_codec;
        report["input_info"]["resolution"] = input_info.resolution;
        report["input_info"]["frame_rate"] = input_info.frame_rate;
        report["input_info"]["bitrate"] = input_info.bitrate;
        
        // Output info section
        report["output_info"]["video_codec"] = options.video_codec;
        report["output_info"]["audio_codec"] = options.audio_codec;
        report["output_info"]["resolution"] = output_info.resolution;
        report["output_info"]["frame_rate"] = output_info.frame_rate;
        report["output_info"]["bitrate"] = output_info.bitrate;
        report["output_info"]["file_size"] = output_info.file_size;
        
        // Quality metrics section (if calculated)
        if (options.calculate_quality_metrics) {
            report["quality_metrics"]["psnr"] = quality_metrics.psnr;
            report["quality_metrics"]["ssim"] = quality_metrics.ssim;
        }
        
        // Performance section
        report["performance"]["encoding_speed"] = performance_metrics.encoding_speed;
        report["performance"]["cpu_usage_avg"] = performance_metrics.cpu_usage_avg;
        report["performance"]["memory_peak_mb"] = performance_metrics.memory_peak_mb;
        
        return report.dump(2); // Pretty print with 2-space indentation
    } catch (const std::exception& e) {
        std::cerr << "Warning: Failed to generate JSON with nlohmann/json: " << e.what() << "\n";
        std::cerr << "Falling back to simple JSON generation\n";
    }
#endif
    
    // Fallback to simple JSON generation
    return generateSimpleJson(options, input_info, output_info, quality_metrics, 
                             performance_metrics, success, start_time, end_time);
}

bool JsonReporter::writeReportToFile(const std::string& json_content, 
                                     const std::string& filename) {
    std::ofstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Error: Could not open file for writing: " << filename << "\n";
        return false;
    }
    
    file << json_content;
    file.close();
    
    return true;
}

std::string JsonReporter::escapeJsonString(const std::string& str) {
    std::string escaped;
    escaped.reserve(str.size() + 16); // Reserve some extra space for escapes
    
    for (char c : str) {
        switch (c) {
            case '"':  escaped += "\\\""; break;
            case '\\': escaped += "\\\\"; break;
            case '\b': escaped += "\\b"; break;
            case '\f': escaped += "\\f"; break;
            case '\n': escaped += "\\n"; break;
            case '\r': escaped += "\\r"; break;
            case '\t': escaped += "\\t"; break;
            default:
                if (c < 0x20) {
                    // Escape other control characters
                    escaped += "\\u";
                    escaped += "0000";
                    escaped[escaped.size() - 2] = "0123456789abcdef"[(c >> 4) & 0xF];
                    escaped[escaped.size() - 1] = "0123456789abcdef"[c & 0xF];
                } else {
                    escaped += c;
                }
                break;
        }
    }
    
    return escaped;
}

std::string JsonReporter::formatTimestamp(const std::chrono::system_clock::time_point& time) {
    auto time_t = std::chrono::system_clock::to_time_t(time);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        time.time_since_epoch()) % 1000;
    
    std::stringstream ss;
    ss << std::put_time(std::gmtime(&time_t), "%Y-%m-%dT%H:%M:%S");
    ss << '.' << std::setfill('0') << std::setw(3) << ms.count() << 'Z';
    return ss.str();
}

std::string JsonReporter::generateSimpleJson(
    const TranscodingOptions& options,
    const VideoInfo& input_info,
    const VideoInfo& output_info,
    const QualityMetrics& quality_metrics,
    const PerformanceMetrics& performance_metrics,
    bool success,
    const std::string& start_time,
    const std::string& end_time
) {
    std::stringstream json;
    
    json << "{\n";
    
    // Transcoding section
    json << "  \"transcoding\": {\n";
    json << "    \"input_file\": \"" << escapeJsonString(options.input_file) << "\",\n";
    json << "    \"output_file\": \"" << escapeJsonString(options.output_file) << "\",\n";
    json << "    \"status\": \"" << (success ? "success" : "failed") << "\",\n";
    json << "    \"start_time\": \"" << escapeJsonString(start_time) << "\",\n";
    json << "    \"end_time\": \"" << escapeJsonString(end_time) << "\",\n";
    json << "    \"duration_seconds\": 0.0\n"; // Would need proper calculation
    json << "  },\n";
    
    // Input info section
    json << "  \"input_info\": {\n";
    json << "    \"duration\": " << input_info.duration << ",\n";
    json << "    \"video_codec\": \"" << escapeJsonString(input_info.video_codec) << "\",\n";
    json << "    \"audio_codec\": \"" << escapeJsonString(input_info.audio_codec) << "\",\n";
    json << "    \"resolution\": \"" << escapeJsonString(input_info.resolution) << "\",\n";
    json << "    \"frame_rate\": " << input_info.frame_rate << ",\n";
    json << "    \"bitrate\": " << input_info.bitrate << "\n";
    json << "  },\n";
    
    // Output info section
    json << "  \"output_info\": {\n";
    json << "    \"video_codec\": \"" << escapeJsonString(options.video_codec) << "\",\n";
    json << "    \"audio_codec\": \"" << escapeJsonString(options.audio_codec) << "\",\n";
    json << "    \"resolution\": \"" << escapeJsonString(output_info.resolution) << "\",\n";
    json << "    \"frame_rate\": " << output_info.frame_rate << ",\n";
    json << "    \"bitrate\": " << output_info.bitrate << ",\n";
    json << "    \"file_size\": " << output_info.file_size << "\n";
    json << "  }";
    
    // Quality metrics section (if calculated)
    if (options.calculate_quality_metrics) {
        json << ",\n  \"quality_metrics\": {\n";
        json << "    \"psnr\": " << std::fixed << std::setprecision(2) << quality_metrics.psnr << ",\n";
        json << "    \"ssim\": " << std::fixed << std::setprecision(4) << quality_metrics.ssim << "\n";
        json << "  }";
    }
    
    // Performance section
    json << ",\n  \"performance\": {\n";
    json << "    \"encoding_speed\": " << std::fixed << std::setprecision(2) << performance_metrics.encoding_speed << ",\n";
    json << "    \"cpu_usage_avg\": " << std::fixed << std::setprecision(1) << performance_metrics.cpu_usage_avg << ",\n";
    json << "    \"memory_peak_mb\": " << std::fixed << std::setprecision(1) << performance_metrics.memory_peak_mb << "\n";
    json << "  }\n";
    
    json << "}\n";
    
    return json.str();
}

} // namespace transcoder 