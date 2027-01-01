#pragma once

#include <memory>

class AudioRing;
class DecoderThread;

class AudioSink
{
public:
    AudioSink();
    ~AudioSink();

    bool open(AudioRing &ring, DecoderThread &clock);
    void close();
    bool isOpen() const;
    void setVolume(double volume);
    void setMuted(bool muted);

private:
    struct Backend;
    std::unique_ptr<Backend> m_backend;
};
