#pragma once

#include <string>
#include <memory>
#include <vector>
#include <chrono>

// Forward declarations for FFmpeg types
struct AVFormatContext;
struct AVCodecContext;
struct AVFrame;
struct AVPacket;
struct SwsContext;

namespace transcoder {

struct TranscodingOptions {
    std::string input_file;
    std::string output_file;
    std::string video_codec = "libx264";
    std::string audio_codec = "aac";
    int crf = 23;
    std::string video_bitrate;
    std::string audio_bitrate;
    std::string preset = "medium";
    bool calculate_quality_metrics = false;
    std::string json_report_file;
    bool verbose = false;
};

struct VideoInfo {
    double duration = 0.0;
    std::string video_codec;
    std::string audio_codec;
    std::string resolution;
    double frame_rate = 0.0;
    int64_t bitrate = 0;
    int64_t file_size = 0;
};

struct QualityMetrics {
    double psnr = 0.0;
    double ssim = 0.0;
};

struct PerformanceMetrics {
    double encoding_speed = 0.0;
    double cpu_usage_avg = 0.0;
    double memory_peak_mb = 0.0;
};

class Transcoder {
public:
    Transcoder();
    ~Transcoder();

    // Main transcoding function
    bool transcode(const TranscodingOptions& options);

    // Get information about the last transcoding session
    const VideoInfo& getInputInfo() const { return input_info_; }
    const VideoInfo& getOutputInfo() const { return output_info_; }
    const QualityMetrics& getQualityMetrics() const { return quality_metrics_; }
    const PerformanceMetrics& getPerformanceMetrics() const { return performance_metrics_; }
    
    // Check if FFmpeg libraries are available
    static bool hasFFmpegLibraries();

private:
    // FFmpeg library implementation
    bool transcodeWithLibraries(const TranscodingOptions& options);
    
    // External binary fallback implementation
    bool transcodeWithBinary(const TranscodingOptions& options);
    
    // Helper methods
    bool openInputFile(const std::string& filename);
    bool openOutputFile(const std::string& filename, const TranscodingOptions& options);
    bool initializeCodecs(const TranscodingOptions& options);
    bool processFrames();
    void cleanup();
    
    // Quality metrics calculation
    bool calculateQualityMetrics(const std::string& original, const std::string& encoded);
    
    // File info extraction
    VideoInfo extractVideoInfo(const std::string& filename);
    VideoInfo extractVideoInfoFromBinary(const std::string& filename);
    
    // Performance monitoring
    void startPerformanceMonitoring();
    void stopPerformanceMonitoring();

private:
    // FFmpeg contexts (only used when libraries are available)
    AVFormatContext* input_fmt_ctx_ = nullptr;
    AVFormatContext* output_fmt_ctx_ = nullptr;
    AVCodecContext* video_dec_ctx_ = nullptr;
    AVCodecContext* audio_dec_ctx_ = nullptr;
    AVCodecContext* video_enc_ctx_ = nullptr;
    AVCodecContext* audio_enc_ctx_ = nullptr;
    SwsContext* sws_ctx_ = nullptr;
    
    // Stream indices
    int video_stream_idx_ = -1;
    int audio_stream_idx_ = -1;
    
    // Transcoding results
    VideoInfo input_info_;
    VideoInfo output_info_;
    QualityMetrics quality_metrics_;
    PerformanceMetrics performance_metrics_;
    
    // Performance monitoring
    std::chrono::steady_clock::time_point start_time_;
    std::chrono::steady_clock::time_point end_time_;
};

} // namespace transcoder 