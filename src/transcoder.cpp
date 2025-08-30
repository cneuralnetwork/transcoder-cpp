#include "../include/transcoder.h"
#include "../include/quality_metrics.h"

#include <iostream>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
#include <sys/wait.h>
#include <regex>

// FFmpeg includes (only when libraries are available)
#ifdef HAVE_FFMPEG_LIBS
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libavutil/opt.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
#include <libavfilter/avfilter.h>
}
#endif

namespace transcoder {

Transcoder::Transcoder() {
#ifdef HAVE_FFMPEG_LIBS
    // Initialize FFmpeg libraries
    av_register_all();
    avformat_network_init();
#endif
}

Transcoder::~Transcoder() {
    cleanup();
}

bool Transcoder::hasFFmpegLibraries() {
#ifdef HAVE_FFMPEG_LIBS
    return true;
#else
    return false;
#endif
}

bool Transcoder::transcode(const TranscodingOptions& options) {
    startPerformanceMonitoring();
    
    // Extract input file information first
    input_info_ = extractVideoInfo(options.input_file);
    
    bool success = false;
    
#ifdef HAVE_FFMPEG_LIBS
    if (hasFFmpegLibraries()) {
        success = transcodeWithLibraries(options);
    } else {
        success = transcodeWithBinary(options);
    }
#else
    success = transcodeWithBinary(options);
#endif
    
    if (success) {
        // Extract output file information
        output_info_ = extractVideoInfo(options.output_file);
        
        // Calculate quality metrics if requested
        if (options.calculate_quality_metrics) {
            quality_metrics_ = QualityCalculator::calculate(
                options.input_file, options.output_file);
        }
    }
    
    stopPerformanceMonitoring();
    return success;
}

#ifdef HAVE_FFMPEG_LIBS
bool Transcoder::transcodeWithLibraries(const TranscodingOptions& options) {
    if (options.verbose) {
        std::cout << "Using FFmpeg libraries for transcoding...\n";
    }
    
    // Open input file
    if (!openInputFile(options.input_file)) {
        return false;
    }
    
    // Open output file
    if (!openOutputFile(options.output_file, options)) {
        return false;
    }
    
    // Initialize codecs
    if (!initializeCodecs(options)) {
        return false;
    }
    
    // Process frames
    bool result = processFrames();
    
    // Write trailer
    if (result && output_fmt_ctx_) {
        av_write_trailer(output_fmt_ctx_);
    }
    
    cleanup();
    return result;
}

bool Transcoder::openInputFile(const std::string& filename) {
    int ret = avformat_open_input(&input_fmt_ctx_, filename.c_str(), nullptr, nullptr);
    if (ret < 0) {
        std::cerr << "Error: Could not open input file '" << filename << "'\n";
        return false;
    }
    
    ret = avformat_find_stream_info(input_fmt_ctx_, nullptr);
    if (ret < 0) {
        std::cerr << "Error: Could not find stream information\n";
        return false;
    }
    
    // Find video and audio streams
    for (unsigned int i = 0; i < input_fmt_ctx_->nb_streams; i++) {
        AVStream* stream = input_fmt_ctx_->streams[i];
        if (stream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && video_stream_idx_ == -1) {
            video_stream_idx_ = i;
        } else if (stream->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && audio_stream_idx_ == -1) {
            audio_stream_idx_ = i;
        }
    }
    
    if (video_stream_idx_ == -1) {
        std::cerr << "Error: No video stream found in input file\n";
        return false;
    }
    
    return true;
}

bool Transcoder::openOutputFile(const std::string& filename, const TranscodingOptions& options) {
    int ret = avformat_alloc_output_context2(&output_fmt_ctx_, nullptr, nullptr, filename.c_str());
    if (!output_fmt_ctx_) {
        std::cerr << "Error: Could not create output context\n";
        return false;
    }
    
    // Open output file
    if (!(output_fmt_ctx_->oformat->flags & AVFMT_NOFILE)) {
        ret = avio_open(&output_fmt_ctx_->pb, filename.c_str(), AVIO_FLAG_WRITE);
        if (ret < 0) {
            std::cerr << "Error: Could not open output file '" << filename << "'\n";
            return false;
        }
    }
    
    return true;
}

bool Transcoder::initializeCodecs(const TranscodingOptions& options) {
    // Initialize video decoder
    if (video_stream_idx_ >= 0) {
        AVStream* video_stream = input_fmt_ctx_->streams[video_stream_idx_];
        const AVCodec* video_decoder = avcodec_find_decoder(video_stream->codecpar->codec_id);
        if (!video_decoder) {
            std::cerr << "Error: Video decoder not found\n";
            return false;
        }
        
        video_dec_ctx_ = avcodec_alloc_context3(video_decoder);
        if (!video_dec_ctx_) {
            std::cerr << "Error: Could not allocate video decoder context\n";
            return false;
        }
        
        avcodec_parameters_to_context(video_dec_ctx_, video_stream->codecpar);
        
        if (avcodec_open2(video_dec_ctx_, video_decoder, nullptr) < 0) {
            std::cerr << "Error: Could not open video decoder\n";
            return false;
        }
        
        // Initialize video encoder
        const AVCodec* video_encoder = avcodec_find_encoder_by_name(options.video_codec.c_str());
        if (!video_encoder) {
            std::cerr << "Error: Video encoder '" << options.video_codec << "' not found\n";
            return false;
        }
        
        video_enc_ctx_ = avcodec_alloc_context3(video_encoder);
        if (!video_enc_ctx_) {
            std::cerr << "Error: Could not allocate video encoder context\n";
            return false;
        }
        
        // Set encoder parameters
        video_enc_ctx_->width = video_dec_ctx_->width;
        video_enc_ctx_->height = video_dec_ctx_->height;
        video_enc_ctx_->pix_fmt = video_encoder->pix_fmts ? video_encoder->pix_fmts[0] : AV_PIX_FMT_YUV420P;
        video_enc_ctx_->time_base = video_stream->time_base;
        video_enc_ctx_->framerate = av_guess_frame_rate(input_fmt_ctx_, video_stream, nullptr);
        
        // Set quality options
        if (!options.video_bitrate.empty()) {
            video_enc_ctx_->bit_rate = std::stoll(options.video_bitrate.substr(0, options.video_bitrate.size()-1)) * 1000;
        } else {
            av_opt_set_int(video_enc_ctx_->priv_data, "crf", options.crf, 0);
        }
        av_opt_set(video_enc_ctx_->priv_data, "preset", options.preset.c_str(), 0);
        
        if (avcodec_open2(video_enc_ctx_, video_encoder, nullptr) < 0) {
            std::cerr << "Error: Could not open video encoder\n";
            return false;
        }
        
        // Create output video stream
        AVStream* out_video_stream = avformat_new_stream(output_fmt_ctx_, nullptr);
        if (!out_video_stream) {
            std::cerr << "Error: Could not create output video stream\n";
            return false;
        }
        
        avcodec_parameters_from_context(out_video_stream->codecpar, video_enc_ctx_);
        out_video_stream->time_base = video_enc_ctx_->time_base;
    }
    
    // Similar initialization for audio codec (simplified for brevity)
    // Audio codec initialization would follow similar pattern
    
    return true;
}

bool Transcoder::processFrames() {
    AVPacket* packet = av_packet_alloc();
    AVFrame* frame = av_frame_alloc();
    AVFrame* enc_frame = av_frame_alloc();
    
    if (!packet || !frame || !enc_frame) {
        std::cerr << "Error: Could not allocate packet/frame\n";
        av_packet_free(&packet);
        av_frame_free(&frame);
        av_frame_free(&enc_frame);
        return false;
    }
    
    // Write format header
    if (avformat_write_header(output_fmt_ctx_, nullptr) < 0) {
        std::cerr << "Error: Could not write output file header\n";
        av_packet_free(&packet);
        av_frame_free(&frame);
        av_frame_free(&enc_frame);
        return false;
    }
    
    // Main transcoding loop
    while (av_read_frame(input_fmt_ctx_, packet) >= 0) {
        if (packet->stream_index == video_stream_idx_) {
            // Decode video frame
            int ret = avcodec_send_packet(video_dec_ctx_, packet);
            if (ret < 0) {
                std::cerr << "Error: Could not send packet for decoding\n";
                break;
            }
            
            while (ret >= 0) {
                ret = avcodec_receive_frame(video_dec_ctx_, frame);
                if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                    break;
                } else if (ret < 0) {
                    std::cerr << "Error: Could not decode frame\n";
                    break;
                }
                
                // Convert frame format if necessary
                enc_frame->format = video_enc_ctx_->pix_fmt;
                enc_frame->width = video_enc_ctx_->width;
                enc_frame->height = video_enc_ctx_->height;
                
                if (av_frame_get_buffer(enc_frame, 0) < 0) {
                    std::cerr << "Error: Could not allocate frame buffer\n";
                    break;
                }
                
                // Scale/convert frame
                if (!sws_ctx_) {
                    sws_ctx_ = sws_getContext(
                        video_dec_ctx_->width, video_dec_ctx_->height, video_dec_ctx_->pix_fmt,
                        video_enc_ctx_->width, video_enc_ctx_->height, video_enc_ctx_->pix_fmt,
                        SWS_BILINEAR, nullptr, nullptr, nullptr);
                }
                
                sws_scale(sws_ctx_, frame->data, frame->linesize, 0, 
                         video_dec_ctx_->height, enc_frame->data, enc_frame->linesize);
                
                enc_frame->pts = frame->pts;
                
                // Encode frame
                ret = avcodec_send_frame(video_enc_ctx_, enc_frame);
                if (ret < 0) {
                    std::cerr << "Error: Could not send frame for encoding\n";
                    break;
                }
                
                while (ret >= 0) {
                    AVPacket* enc_packet = av_packet_alloc();
                    ret = avcodec_receive_packet(video_enc_ctx_, enc_packet);
                    if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                        av_packet_free(&enc_packet);
                        break;
                    } else if (ret < 0) {
                        std::cerr << "Error: Could not encode frame\n";
                        av_packet_free(&enc_packet);
                        break;
                    }
                    
                    enc_packet->stream_index = 0; // Video stream
                    av_packet_rescale_ts(enc_packet, video_enc_ctx_->time_base, 
                                        output_fmt_ctx_->streams[0]->time_base);
                    
                    ret = av_interleaved_write_frame(output_fmt_ctx_, enc_packet);
                    av_packet_free(&enc_packet);
                    
                    if (ret < 0) {
                        std::cerr << "Error: Could not write encoded packet\n";
                        break;
                    }
                }
                
                av_frame_unref(enc_frame);
            }
        }
        
        av_packet_unref(packet);
    }
    
    // Flush encoders
    avcodec_send_frame(video_enc_ctx_, nullptr);
    
    AVPacket* enc_packet = av_packet_alloc();
    while (avcodec_receive_packet(video_enc_ctx_, enc_packet) >= 0) {
        enc_packet->stream_index = 0;
        av_packet_rescale_ts(enc_packet, video_enc_ctx_->time_base, 
                           output_fmt_ctx_->streams[0]->time_base);
        av_interleaved_write_frame(output_fmt_ctx_, enc_packet);
        av_packet_unref(enc_packet);
    }
    av_packet_free(&enc_packet);
    
    av_packet_free(&packet);
    av_frame_free(&frame);
    av_frame_free(&enc_frame);
    
    return true;
}

void Transcoder::cleanup() {
    if (sws_ctx_) {
        sws_freeContext(sws_ctx_);
        sws_ctx_ = nullptr;
    }
    
    if (video_dec_ctx_) {
        avcodec_free_context(&video_dec_ctx_);
    }
    if (audio_dec_ctx_) {
        avcodec_free_context(&audio_dec_ctx_);
    }
    if (video_enc_ctx_) {
        avcodec_free_context(&video_enc_ctx_);
    }
    if (audio_enc_ctx_) {
        avcodec_free_context(&audio_enc_ctx_);
    }
    
    if (input_fmt_ctx_) {
        avformat_close_input(&input_fmt_ctx_);
    }
    if (output_fmt_ctx_) {
        if (!(output_fmt_ctx_->oformat->flags & AVFMT_NOFILE)) {
            avio_closep(&output_fmt_ctx_->pb);
        }
        avformat_free_context(output_fmt_ctx_);
        output_fmt_ctx_ = nullptr;
    }
}

VideoInfo Transcoder::extractVideoInfo(const std::string& filename) {
    if (hasFFmpegLibraries()) {
        AVFormatContext* fmt_ctx = nullptr;
        VideoInfo info;
        
        if (avformat_open_input(&fmt_ctx, filename.c_str(), nullptr, nullptr) >= 0) {
            if (avformat_find_stream_info(fmt_ctx, nullptr) >= 0) {
                info.duration = fmt_ctx->duration / (double)AV_TIME_BASE;
                
                for (unsigned int i = 0; i < fmt_ctx->nb_streams; i++) {
                    AVStream* stream = fmt_ctx->streams[i];
                    if (stream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
                        const AVCodec* codec = avcodec_find_decoder(stream->codecpar->codec_id);
                        info.video_codec = codec ? codec->name : "unknown";
                        info.resolution = std::to_string(stream->codecpar->width) + "x" + 
                                        std::to_string(stream->codecpar->height);
                        info.frame_rate = av_q2d(stream->avg_frame_rate);
                        info.bitrate = stream->codecpar->bit_rate;
                    }
                    else if (stream->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
                        const AVCodec* codec = avcodec_find_decoder(stream->codecpar->codec_id);
                        info.audio_codec = codec ? codec->name : "unknown";
                    }
                }
            }
            avformat_close_input(&fmt_ctx);
        }
        
        // Get file size
        struct stat st;
        if (stat(filename.c_str(), &st) == 0) {
            info.file_size = st.st_size;
        }
        
        return info;
    } else {
        return extractVideoInfoFromBinary(filename);
    }
}

#else
bool Transcoder::transcodeWithLibraries(const TranscodingOptions& options) {
    // This should never be called when HAVE_FFMPEG_LIBS is not defined
    return false;
}

void Transcoder::cleanup() {
    // No cleanup needed when using binary fallback
}

VideoInfo Transcoder::extractVideoInfo(const std::string& filename) {
    return extractVideoInfoFromBinary(filename);
}
#endif

bool Transcoder::transcodeWithBinary(const TranscodingOptions& options) {
    if (options.verbose) {
        std::cout << "Using external ffmpeg binary for transcoding...\n";
    }
    
    // Check if ffmpeg binary is available
    if (system("which ffmpeg > /dev/null 2>&1") != 0) {
        std::cerr << "Error: ffmpeg binary not found in PATH\n";
        return false;
    }
    
    // Build ffmpeg command
    std::stringstream cmd;
    cmd << "ffmpeg -y -i \"" << options.input_file << "\"";
    
    // Video codec options
    cmd << " -c:v " << options.video_codec;
    if (!options.video_bitrate.empty()) {
        cmd << " -b:v " << options.video_bitrate;
    } else {
        cmd << " -crf " << options.crf;
    }
    cmd << " -preset " << options.preset;
    
    // Audio codec options  
    cmd << " -c:a " << options.audio_codec;
    if (!options.audio_bitrate.empty()) {
        cmd << " -b:a " << options.audio_bitrate;
    }
    
    cmd << " \"" << options.output_file << "\"";
    
    if (!options.verbose) {
        cmd << " 2>/dev/null";
    }
    
    if (options.verbose) {
        std::cout << "Executing: " << cmd.str() << "\n";
    }
    
    // Execute ffmpeg command
    int result = system(cmd.str().c_str());
    
    return WEXITSTATUS(result) == 0;
}

VideoInfo Transcoder::extractVideoInfoFromBinary(const std::string& filename) {
    VideoInfo info;
    
    // Use ffprobe to get video information
    std::stringstream cmd;
    cmd << "ffprobe -v quiet -print_format json -show_format -show_streams \"" 
        << filename << "\" 2>/dev/null";
    
    FILE* pipe = popen(cmd.str().c_str(), "r");
    if (!pipe) {
        return info;
    }
    
    std::string ffprobe_output;
    char buffer[1024];
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        ffprobe_output += buffer;
    }
    pclose(pipe);
    
    // Parse JSON output (simplified parsing)
    std::regex duration_regex("\"duration\"\\s*:\\s*\"([^\"]+)\"");
    std::regex width_regex("\"width\"\\s*:\\s*(\\d+)");
    std::regex height_regex("\"height\"\\s*:\\s*(\\d+)");
    std::regex codec_name_regex("\"codec_name\"\\s*:\\s*\"([^\"]+)\"");
    std::regex bit_rate_regex("\"bit_rate\"\\s*:\\s*\"(\\d+)\"");
    std::regex r_frame_rate_regex("\"r_frame_rate\"\\s*:\\s*\"([^\"]+)\"");
    
    std::smatch match;
    
    if (std::regex_search(ffprobe_output, match, duration_regex)) {
        info.duration = std::stod(match[1].str());
    }
    
    if (std::regex_search(ffprobe_output, match, width_regex)) {
        int width = std::stoi(match[1].str());
        if (std::regex_search(ffprobe_output, match, height_regex)) {
            int height = std::stoi(match[1].str());
            info.resolution = std::to_string(width) + "x" + std::to_string(height);
        }
    }
    
    // Parse frame rate
    if (std::regex_search(ffprobe_output, match, r_frame_rate_regex)) {
        std::string rate_str = match[1].str();
        size_t slash_pos = rate_str.find('/');
        if (slash_pos != std::string::npos) {
            double num = std::stod(rate_str.substr(0, slash_pos));
            double den = std::stod(rate_str.substr(slash_pos + 1));
            if (den != 0) {
                info.frame_rate = num / den;
            }
        }
    }
    
    // Get file size
    struct stat st;
    if (stat(filename.c_str(), &st) == 0) {
        info.file_size = st.st_size;
    }
    
    return info;
}

void Transcoder::startPerformanceMonitoring() {
    start_time_ = std::chrono::steady_clock::now();
}

void Transcoder::stopPerformanceMonitoring() {
    end_time_ = std::chrono::steady_clock::now();
    
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time_ - start_time_);
    
    // Calculate encoding speed
    if (input_info_.duration > 0 && duration.count() > 0) {
        performance_metrics_.encoding_speed = 
            input_info_.duration / (duration.count() / 1000.0);
    }
    
    // Note: CPU and memory usage monitoring would require platform-specific code
    // For simplicity, we'll set placeholder values
    performance_metrics_.cpu_usage_avg = 0.0;
    performance_metrics_.memory_peak_mb = 0.0;
}

} // namespace transcoder 