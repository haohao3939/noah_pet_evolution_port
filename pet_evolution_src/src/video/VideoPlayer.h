#pragma once

#include <SDL.h>
#include <deque>
#include <string>

struct AVCodecContext;
struct AVFormatContext;
struct AVFrame;
struct AVPacket;
struct SwrContext;
struct SwsContext;

namespace pe {

class VideoPlayer {
public:
    VideoPlayer() = default;
    ~VideoPlayer();

    VideoPlayer(const VideoPlayer&) = delete;
    VideoPlayer& operator=(const VideoPlayer&) = delete;

    bool open(SDL_Renderer* renderer, const std::string& utf8Path,
              bool enableAudio, int mixVolume, bool muted);
    void close();

    void update(double dt);
    void render(SDL_Renderer* renderer, int logicalW, int logicalH) const;
    void setVolume(int mixVolume, bool muted);

    bool isOpen() const { return m_fmt != nullptr; }
    bool isFinished() const { return m_finished; }
    int width() const { return m_width; }
    int height() const { return m_height; }
    int decodedVideoFrames() const { return m_decodedVideoFrames; }
    int decodedAudioFrames() const { return m_decodedAudioFrames; }

private:
    void clearPackets();
    bool demuxNextPacket();
    bool decodeNextAudioPacket();
    bool decodeNextVideoFrame(double& outPtsSec);
    void uploadPendingYuvFrame();

    AVFormatContext* m_fmt = nullptr;
    AVCodecContext* m_videoCodec = nullptr;
    AVCodecContext* m_audioCodec = nullptr;
    SwsContext* m_sws = nullptr;
    SwrContext* m_swr = nullptr;
    AVFrame* m_rawFrame = nullptr;
    AVFrame* m_yuvFrame = nullptr;
    AVFrame* m_audioFrame = nullptr;

    SDL_Texture* m_texture = nullptr;
    SDL_AudioDeviceID m_audioDev = 0;

    std::deque<AVPacket*> m_videoPkts;
    std::deque<AVPacket*> m_audioPkts;

    int m_videoStreamIdx = -1;
    int m_audioStreamIdx = -1;
    int m_width = 0;
    int m_height = 0;
    double m_videoTimeBase = 1.0 / 24.0;
    double m_audioTimeBase = 1.0 / 44100.0;
    double m_frameDurationSec = 1.0 / 24.0;

    bool m_enableAudio = false;
    int m_mixVolume = 64;
    bool m_muted = false;

    bool m_demuxEof = false;
    bool m_videoFlushSent = false;
    bool m_audioFlushSent = false;
    bool m_videoEof = false;
    bool m_audioEof = false;
    bool m_pendingValid = false;
    bool m_finished = false;

    double m_clockSec = 0.0;
    double m_pendingPtsSec = 0.0;
    double m_lastVideoPtsSec = 0.0;
    double m_headlessAudioClockSec = 0.0;

    int m_decodedVideoFrames = 0;
    int m_decodedAudioFrames = 0;
};

} // namespace pe
