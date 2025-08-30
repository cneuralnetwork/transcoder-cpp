#include "../include/quality_metrics.h"
#include "../include/transcoder.h"

#include <iostream>
#include <sstream>
#include <regex>
#include <cstdio>
#include <cstdlib>

#ifdef HAVE_FFMPEG_LIBS
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
}
#endif

namespace transcoder {

QualityMetrics QualityCalculator::calculate(const std::string& reference_file, 
                                           const std::string& encoded_file) {
#ifdef HAVE_FFMPEG_LIBS
    if (Transcoder::hasFFmpegLibraries()) {
        return calculateWithLibraries(reference_file, encoded_file);
    }
#endif
    return calculateWithBinary(reference_file, encoded_file);
}

#ifdef HAVE_FFMPEG_LIBS
QualityMetrics QualityCalculator::calculateWithLibraries(const std::string& reference_file,
                                                        const std::string& encoded_file) {
    QualityMetrics metrics;
    
    // For simplicity, we'll use the binary approach even when libraries are available
    // A full implementation would use AVFilter to compute PSNR/SSIM directly
    // This would require significant additional code for filter graph setup
    return calculateWithBinary(reference_file, encoded_file);
}
#else
QualityMetrics QualityCalculator::calculateWithLibraries(const std::string& reference_file,
                                                        const std::string& encoded_file) {
    // Libraries not available, fallback to binary
    return calculateWithBinary(reference_file, encoded_file);
}
#endif

QualityMetrics QualityCalculator::calculateWithBinary(const std::string& reference_file,
                                                     const std::string& encoded_file) {
    QualityMetrics metrics;
    
    // Check if ffmpeg binary is available
    if (system("which ffmpeg > /dev/null 2>&1") != 0) {
        std::cerr << "Warning: ffmpeg binary not found, cannot calculate quality metrics\n";
        return metrics;
    }
    
    // Calculate PSNR using ffmpeg
    std::stringstream psnr_cmd;
    psnr_cmd << "ffmpeg -i \"" << reference_file << "\" -i \"" << encoded_file 
             << "\" -lavfi psnr=stats_file=/dev/stdout -f null - 2>/dev/null | tail -1";
    
    FILE* psnr_pipe = popen(psnr_cmd.str().c_str(), "r");
    if (psnr_pipe) {
        std::string psnr_output;
        char buffer[1024];
        while (fgets(buffer, sizeof(buffer), psnr_pipe) != nullptr) {
            psnr_output += buffer;
        }
        pclose(psnr_pipe);
        
        metrics.psnr = parsePSNR(psnr_output);
    }
    
    // Calculate SSIM using ffmpeg
    std::stringstream ssim_cmd;
    ssim_cmd << "ffmpeg -i \"" << reference_file << "\" -i \"" << encoded_file 
             << "\" -lavfi ssim=stats_file=/dev/stdout -f null - 2>/dev/null | tail -1";
    
    FILE* ssim_pipe = popen(ssim_cmd.str().c_str(), "r");
    if (ssim_pipe) {
        std::string ssim_output;
        char buffer[1024];
        while (fgets(buffer, sizeof(buffer), ssim_pipe) != nullptr) {
            ssim_output += buffer;
        }
        pclose(ssim_pipe);
        
        metrics.ssim = parseSSIM(ssim_output);
    }
    
    return metrics;
}

double QualityCalculator::parsePSNR(const std::string& ffmpeg_output) {
    // Parse PSNR from FFmpeg output
    // Format example: "n:240 mse_avg:1.23 mse_y:1.45 mse_u:1.01 mse_v:1.23 psnr_avg:47.23 psnr_y:46.51 psnr_u:48.08 psnr_v:47.23"
    std::regex psnr_regex(R"(psnr_avg:([0-9]+\.?[0-9]*))");
    std::smatch match;
    
    if (std::regex_search(ffmpeg_output, match, psnr_regex)) {
        try {
            return std::stod(match[1].str());
        } catch (const std::exception& e) {
            std::cerr << "Warning: Failed to parse PSNR value: " << e.what() << "\n";
        }
    }
    
    return 0.0;
}

double QualityCalculator::parseSSIM(const std::string& ffmpeg_output) {
    // Parse SSIM from FFmpeg output
    // Format example: "n:240 Y:0.98234 U:0.99123 V:0.98876 All:0.98744 (15.123456)"
    std::regex ssim_regex(R"(All:([0-9]+\.?[0-9]*))");
    std::smatch match;
    
    if (std::regex_search(ffmpeg_output, match, ssim_regex)) {
        try {
            return std::stod(match[1].str());
        } catch (const std::exception& e) {
            std::cerr << "Warning: Failed to parse SSIM value: " << e.what() << "\n";
        }
    }
    
    return 0.0;
}

} // namespace transcoder 