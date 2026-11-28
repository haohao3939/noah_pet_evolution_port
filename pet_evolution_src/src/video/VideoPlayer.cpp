#include "video/VideoPlayer.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/imgutils.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

#include <SDL_mixer.h>
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <vector>

namespace pe {

namespace {

constexpr int kOutSampleRate = 44100;
constexpr int kOutChannels = 2;
constexpr Uint32 kTargetQueuedAudioBytes = kOutSampleRate * kOutChannels * sizeof(int16_t) / 3;

} // namespace

VideoPlayer::~VideoPlayer() {
    close();
}

void VideoPlayer::clearPackets() {
    for (AVPacket* pkt : m_videoPkts) {
        av_packet_free(&pkt);
    }
    m_videoPkts.clear();

    for (AVPacket* pkt : m_audioPkts) {
        av_packet_free(&pkt);
    }
    m_audioPkts.clear();
}

void VideoPlayer::close() {
    clearPackets();

    if (m_audioDev != 0) {
        SDL_PauseAudioDevice(m_audioDev, 1);
        SDL_ClearQueuedAudio(m_audioDev);
        SDL_CloseAudioDevice(m_audioDev);
        m_audioDev = 0;
    }

    if (m_texture) {
        SDL_DestroyTexture(m_texture);
        m_texture = nullptr;
    }

    if (m_sws) {
        sws_freeContext(m_sws);
        m_sws = nullptr;
    }
    if (m_swr) {
        swr_free(&m_swr);
    }
    if (m_rawFrame) {
        av_frame_free(&m_rawFrame);
    }
    if (m_yuvFrame) {
        av_frame_free(&m_yuvFrame);
    }
    if (m_audioFrame) {
        av_frame_free(&m_audioFrame);
    }
    if (m_videoCodec) {
        avcodec_free_context(&m_videoCodec);
    }
    if (m_audioCodec) {
        avcodec_free_context(&m_audioCodec);
    }
    if (m_fmt) {
        avformat_close_input(&m_fmt);
    }

    m_videoStreamIdx = -1;
    m_audioStreamIdx = -1;
    m_width = 0;
    m_height = 0;
    m_demuxEof = false;
    m_videoFlushSent = false;
    m_audioFlushSent = false;
    m_videoEof = false;
    m_audioEof = false;
    m_pendingValid = false;
    m_finished = false;
    m_clockSec = 0.0;
    m_pendingPtsSec = 0.0;
    m_lastVideoPtsSec = 0.0;
    m_headlessAudioClockSec = 0.0;
    m_decodedVideoFrames = 0;
    m_decodedAudioFrames = 0;
}

bool VideoPlayer::open(SDL_Renderer* renderer, const std::string& utf8Path,
                       bool enableAudio, int mixVolume, bool muted) {
    close();
    if (!renderer || utf8Path.empty()) return false;

    m_enableAudio = enableAudio;
    m_mixVolume = std::clamp(mixVolume, 0, MIX_MAX_VOLUME);
    m_muted = muted;

    if (avformat_open_input(&m_fmt, utf8Path.c_str(), nullptr, nullptr) < 0) {
        std::cerr << "[Video] Failed to open: " << utf8Path << "\n";
        close();
        return false;
    }
    if (avformat_find_stream_info(m_fmt, nullptr) < 0) {
        std::cerr << "[Video] Failed to inspect streams: " << utf8Path << "\n";
        close();
        return false;
    }

    const AVCodec* vDec = nullptr;
    m_videoStreamIdx = av_find_best_stream(m_fmt, AVMEDIA_TYPE_VIDEO, -1, -1, &vDec, 0);
    if (m_videoStreamIdx < 0 || !vDec) {
        std::cerr << "[Video] No supported video stream: " << utf8Path << "\n";
        close();
        return false;
    }

    AVStream* vStream = m_fmt->streams[m_videoStreamIdx];
    m_videoCodec = avcodec_alloc_context3(vDec);
    if (!m_videoCodec ||
        avcodec_parameters_to_context(m_videoCodec, vStream->codecpar) < 0 ||
        avcodec_open2(m_videoCodec, vDec, nullptr) < 0) {
        std::cerr << "[Video] Failed to initialize video decoder: " << utf8Path << "\n";
        close();
        return false;
    }

    m_width = std::max(1, m_videoCodec->width);
    m_height = std::max(1, m_videoCodec->height);
    m_videoTimeBase = (vStream->time_base.den > 0 && vStream->time_base.num > 0)
                          ? av_q2d(vStream->time_base)
                          : (1.0 / 24.0);
    double fps = 24.0;
    if (vStream->avg_frame_rate.num > 0 && vStream->avg_frame_rate.den > 0) {
        fps = av_q2d(vStream->avg_frame_rate);
    } else if (vStream->r_frame_rate.num > 0 && vStream->r_frame_rate.den > 0) {
        fps = av_q2d(vStream->r_frame_rate);
    }
    m_frameDurationSec = (fps > 0.1) ? (1.0 / fps) : (1.0 / 24.0);

    m_rawFrame = av_frame_alloc();
    m_yuvFrame = av_frame_alloc();
    m_audioFrame = av_frame_alloc();
    if (!m_rawFrame || !m_yuvFrame || !m_audioFrame) {
        close();
        return false;
    }

    m_yuvFrame->format = AV_PIX_FMT_YUV420P;
    m_yuvFrame->width = m_width;
    m_yuvFrame->height = m_height;
    if (av_frame_get_buffer(m_yuvFrame, 32) < 0) {
        close();
        return false;
    }

    m_sws = sws_getContext(m_width, m_height, m_videoCodec->pix_fmt,
                           m_width, m_height, AV_PIX_FMT_YUV420P,
                           SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (!m_sws) {
        close();
        return false;
    }

    m_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_IYUV,
                                  SDL_TEXTUREACCESS_STREAMING, m_width, m_height);
    if (!m_texture) {
        std::cerr << "[Video] SDL_CreateTexture failed: " << SDL_GetError() << "\n";
        close();
        return false;
    }

    // Optional audio stream
    const AVCodec* aDec = nullptr;
    m_audioStreamIdx = av_find_best_stream(m_fmt, AVMEDIA_TYPE_AUDIO, -1, -1, &aDec, 0);
    if (m_audioStreamIdx >= 0 && aDec) {
        AVStream* aStream = m_fmt->streams[m_audioStreamIdx];
        m_audioCodec = avcodec_alloc_context3(aDec);
        if (m_audioCodec &&
            avcodec_parameters_to_context(m_audioCodec, aStream->codecpar) >= 0 &&
            avcodec_open2(m_audioCodec, aDec, nullptr) >= 0) {
            m_audioTimeBase = (aStream->time_base.den > 0 && aStream->time_base.num > 0)
                                  ? av_q2d(aStream->time_base)
                                  : (1.0 / 44100.0);

            AVChannelLayout outLayout{};
            av_channel_layout_default(&outLayout, kOutChannels);
            AVChannelLayout inLayout{};
            if (m_audioCodec->ch_layout.nb_channels > 0) {
                av_channel_layout_copy(&inLayout, &m_audioCodec->ch_layout);
            } else {
                av_channel_layout_default(&inLayout, 1);
            }

            if (swr_alloc_set_opts2(&m_swr,
                                    &outLayout, AV_SAMPLE_FMT_S16, kOutSampleRate,
                                    &inLayout, m_audioCodec->sample_fmt,
                                    std::max(8000, m_audioCodec->sample_rate),
                                    0, nullptr) < 0 ||
                swr_init(m_swr) < 0) {
                swr_free(&m_swr);
                avcodec_free_context(&m_audioCodec);
                m_audioStreamIdx = -1;
            }
            av_channel_layout_uninit(&outLayout);
            av_channel_layout_uninit(&inLayout);

            if (m_enableAudio && m_audioCodec && m_swr) {
                SDL_AudioSpec want{};
                want.freq = kOutSampleRate;
                want.format = AUDIO_S16SYS;
                want.channels = kOutChannels;
                want.samples = 1024;
                m_audioDev = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
                if (m_audioDev != 0) {
                    SDL_PauseAudioDevice(m_audioDev, 0);
                } else {
                    std::cerr << "[Video] SDL_OpenAudioDevice failed: " << SDL_GetError() << "\n";
                }
            }
        } else {
            if (m_audioCodec) avcodec_free_context(&m_audioCodec);
            m_audioStreamIdx = -1;
        }
    } else {
        m_audioStreamIdx = -1;
        m_audioEof = true;
    }

    // Pre-decode frame 0 so render() has immediate pixels, then stage next frame
    double firstPts = 0.0;
    if (decodeNextVideoFrame(firstPts)) {
        m_lastVideoPtsSec = firstPts;
        uploadPendingYuvFrame();
        double nextPts = 0.0;
        if (decodeNextVideoFrame(nextPts)) {
            m_pendingValid = true;
            m_pendingPtsSec = nextPts;
        } else {
            m_videoEof = true;
        }
    } else {
        m_videoEof = true;
        m_finished = true;
    }

    return true;
}

void VideoPlayer::setVolume(int mixVolume, bool muted) {
    m_mixVolume = std::clamp(mixVolume, 0, MIX_MAX_VOLUME);
    m_muted = muted;
}

bool VideoPlayer::demuxNextPacket() {
    if (m_demuxEof || !m_fmt) return false;
    AVPacket* pkt = av_packet_alloc();
    if (!pkt) return false;
    int ret = av_read_frame(m_fmt, pkt);
    if (ret < 0) {
        av_packet_free(&pkt);
        m_demuxEof = true;
        return false;
    }
    if (pkt->stream_index == m_videoStreamIdx) {
        m_videoPkts.push_back(pkt);
    } else if (pkt->stream_index == m_audioStreamIdx) {
        m_audioPkts.push_back(pkt);
    } else {
        av_packet_free(&pkt);
    }
    return true;
}

bool VideoPlayer::decodeNextAudioPacket() {
    if (!m_audioCodec || !m_swr || m_audioEof) return false;

    while (m_audioPkts.empty() && !m_demuxEof) {
        demuxNextPacket();
    }

    AVPacket* pkt = nullptr;
    if (!m_audioPkts.empty()) {
        pkt = m_audioPkts.front();
        m_audioPkts.pop_front();
    } else if (!m_audioFlushSent) {
        m_audioFlushSent = true;
    } else {
        m_audioEof = true;
        return false;
    }

    int sendRet = avcodec_send_packet(m_audioCodec, pkt);
    if (pkt) av_packet_free(&pkt);
    if (sendRet < 0 && sendRet != AVERROR(EAGAIN) && sendRet != AVERROR_EOF) {
        return false;
    }

    bool decodedAny = false;
    std::vector<int16_t> pcm;
    while (true) {
        int r = avcodec_receive_frame(m_audioCodec, m_audioFrame);
        if (r == AVERROR(EAGAIN)) break;
        if (r == AVERROR_EOF) {
            m_audioEof = true;
            break;
        }
        if (r < 0) break;

        decodedAny = true;
        ++m_decodedAudioFrames;
        if (m_audioFrame->pts != AV_NOPTS_VALUE) {
            m_headlessAudioClockSec = static_cast<double>(m_audioFrame->pts) * m_audioTimeBase;
        } else {
            m_headlessAudioClockSec +=
                static_cast<double>(m_audioFrame->nb_samples) / std::max(8000, m_audioCodec->sample_rate);
        }

        int maxOutSamples = swr_get_out_samples(m_swr, m_audioFrame->nb_samples) + 32;
        pcm.resize(static_cast<size_t>(std::max(1, maxOutSamples) * kOutChannels));
        uint8_t* outPlanes[1] = {reinterpret_cast<uint8_t*>(pcm.data())};
        const uint8_t* const* inPlanes =
            const_cast<const uint8_t* const*>(m_audioFrame->extended_data);
        int converted = swr_convert(m_swr, outPlanes, maxOutSamples, inPlanes, m_audioFrame->nb_samples);
        if (converted > 0 && m_audioDev != 0) {
            size_t totalSamples = static_cast<size_t>(converted * kOutChannels);
            if (m_muted || m_mixVolume <= 0) {
                std::fill(pcm.begin(), pcm.begin() + static_cast<std::ptrdiff_t>(totalSamples), int16_t{0});
            } else if (m_mixVolume < MIX_MAX_VOLUME) {
                const int scale = m_mixVolume;
                for (size_t i = 0; i < totalSamples; ++i) {
                    pcm[i] = static_cast<int16_t>((static_cast<int32_t>(pcm[i]) * scale) / MIX_MAX_VOLUME);
                }
            }
            SDL_QueueAudio(m_audioDev, pcm.data(), static_cast<Uint32>(totalSamples * sizeof(int16_t)));
        }
        av_frame_unref(m_audioFrame);
    }

    return decodedAny;
}

bool VideoPlayer::decodeNextVideoFrame(double& outPtsSec) {
    if (!m_videoCodec || !m_sws || m_videoEof) return false;

    while (true) {
        int r = avcodec_receive_frame(m_videoCodec, m_rawFrame);
        if (r == 0) {
            av_frame_make_writable(m_yuvFrame);
            sws_scale(m_sws, m_rawFrame->data, m_rawFrame->linesize, 0, m_height,
                      m_yuvFrame->data, m_yuvFrame->linesize);

            int64_t ts = m_rawFrame->best_effort_timestamp;
            if (ts != AV_NOPTS_VALUE) {
                outPtsSec = static_cast<double>(ts) * m_videoTimeBase;
            } else {
                outPtsSec = static_cast<double>(m_decodedVideoFrames) * m_frameDurationSec;
            }
            ++m_decodedVideoFrames;
            av_frame_unref(m_rawFrame);
            return true;
        }
        if (r == AVERROR_EOF) {
            m_videoEof = true;
            return false;
        }
        if (r != AVERROR(EAGAIN)) {
            m_videoEof = true;
            return false;
        }

        while (m_videoPkts.empty() && !m_demuxEof) {
            demuxNextPacket();
        }
        if (!m_videoPkts.empty()) {
            AVPacket* pkt = m_videoPkts.front();
            m_videoPkts.pop_front();
            int sr = avcodec_send_packet(m_videoCodec, pkt);
            av_packet_free(&pkt);
            if (sr < 0 && sr != AVERROR(EAGAIN) && sr != AVERROR_EOF) {
                m_videoEof = true;
                return false;
            }
        } else if (!m_videoFlushSent) {
            m_videoFlushSent = true;
            avcodec_send_packet(m_videoCodec, nullptr);
        } else {
            m_videoEof = true;
            return false;
        }
    }
}

void VideoPlayer::uploadPendingYuvFrame() {
    if (!m_texture || !m_yuvFrame) return;
    SDL_UpdateYUVTexture(
        m_texture, nullptr,
        m_yuvFrame->data[0], m_yuvFrame->linesize[0],
        m_yuvFrame->data[1], m_yuvFrame->linesize[1],
        m_yuvFrame->data[2], m_yuvFrame->linesize[2]);
}

void VideoPlayer::update(double dt) {
    if (!m_fmt || m_finished) return;
    m_clockSec += std::max(0.0, dt);

    if (m_audioCodec && !m_audioEof) {
        int safety = 64;
        if (m_audioDev != 0) {
            while (!m_audioEof && safety-- > 0 && SDL_GetQueuedAudioSize(m_audioDev) < kTargetQueuedAudioBytes) {
                if (!decodeNextAudioPacket() && m_audioEof) break;
            }
        } else {
            while (!m_audioEof && safety-- > 0 && m_headlessAudioClockSec < m_clockSec + 0.05) {
                if (!decodeNextAudioPacket() && m_audioEof) break;
            }
        }
    }

    int catchupBudget = 4;
    while (m_pendingValid && m_pendingPtsSec <= m_clockSec && catchupBudget-- > 0) {
        m_lastVideoPtsSec = m_pendingPtsSec;
        uploadPendingYuvFrame();

        double nextPts = 0.0;
        if (decodeNextVideoFrame(nextPts)) {
            m_pendingValid = true;
            m_pendingPtsSec = nextPts;
        } else {
            m_pendingValid = false;
            m_videoEof = true;
        }
    }

    if (m_videoEof && !m_pendingValid) {
        if (m_audioDev != 0) {
            if (SDL_GetQueuedAudioSize(m_audioDev) == 0 || m_clockSec > m_lastVideoPtsSec + 0.35) {
                m_finished = true;
            }
        } else {
            m_finished = true;
        }
    }
}

void VideoPlayer::render(SDL_Renderer* renderer, int logicalW, int logicalH) const {
    if (!renderer || !m_texture) return;
    SDL_Rect dst{0, 0, logicalW, logicalH};
    SDL_RenderCopy(renderer, m_texture, nullptr, &dst);
}

} // namespace pe
