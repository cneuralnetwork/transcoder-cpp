#pragma once

#include <string>
#include <chrono>

namespace transcoder {

struct TranscodingOptions;
struct VideoInfo;
struct QualityMetrics;
struct PerformanceMetrics;

class JsonReporter {
public:
    // Generate JSON report from transcoding session
    static std::string generateReport(
        const TranscodingOptions& options,
        const VideoInfo& input_info,
        const VideoInfo& output_info,
        const QualityMetrics& quality_metrics,
        const PerformanceMetrics& performance_metrics,
        bool success,
        const std::string& start_time,
        const std::string& end_time
    );
    
    // Write JSON report to file
    static bool writeReportToFile(const std::string& json_content, 
                                 const std::string& filename);

private:
    // Helper methods for JSON generation
    static std::string escapeJsonString(const std::string& str);
    static std::string formatTimestamp(const std::chrono::system_clock::time_point& time);
    
    // Simple JSON generation (fallback if nlohmann/json not available)
    static std::string generateSimpleJson(
        const TranscodingOptions& options,
        const VideoInfo& input_info,
        const VideoInfo& output_info,
        const QualityMetrics& quality_metrics,
        const PerformanceMetrics& performance_metrics,
        bool success,
        const std::string& start_time,
        const std::string& end_time
    );
};

} // namespace transcoder 