#pragma once

#include <string>

namespace transcoder {

struct QualityMetrics;

class QualityCalculator {
public:
    // Calculate PSNR and SSIM between two video files
    static QualityMetrics calculate(const std::string& reference_file, 
                                   const std::string& encoded_file);
    
    // Calculate using FFmpeg libraries (if available)
    static QualityMetrics calculateWithLibraries(const std::string& reference_file,
                                                 const std::string& encoded_file);
    
    // Calculate using external ffmpeg binary
    static QualityMetrics calculateWithBinary(const std::string& reference_file,
                                             const std::string& encoded_file);

private:
    // Parse PSNR/SSIM values from ffmpeg output
    static double parsePSNR(const std::string& ffmpeg_output);
    static double parseSSIM(const std::string& ffmpeg_output);
};

} // namespace transcoder 