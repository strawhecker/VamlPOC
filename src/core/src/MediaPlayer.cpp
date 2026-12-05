// VAML MediaPlayer implementation — WPF MediaPlayer (Media/MediaPlayer.cs).
#include "vaml/core/MediaPlayer.h"

#include <utility>

namespace vaml {

MediaPlayer::MediaPlayer() = default;
MediaPlayer::~MediaPlayer() = default;

int MediaPlayer::add_media_opened(simple_handler h)
{
    mediaOpened_.push_back(std::move(h));
    return static_cast<int>(mediaOpened_.size()) - 1;
}
int MediaPlayer::add_media_ended(simple_handler h)
{
    mediaEnded_.push_back(std::move(h));
    return static_cast<int>(mediaEnded_.size()) - 1;
}
int MediaPlayer::add_buffering_started(simple_handler h)
{
    bufferingStarted_.push_back(std::move(h));
    return static_cast<int>(bufferingStarted_.size()) - 1;
}
int MediaPlayer::add_buffering_ended(simple_handler h)
{
    bufferingEnded_.push_back(std::move(h));
    return static_cast<int>(bufferingEnded_.size()) - 1;
}
int MediaPlayer::add_media_failed(exception_handler h)
{
    mediaFailed_.push_back(std::move(h));
    return static_cast<int>(mediaFailed_.size()) - 1;
}
int MediaPlayer::add_media_clock_changed(simple_handler h)
{
    mediaClockChanged_.push_back(std::move(h));
    return static_cast<int>(mediaClockChanged_.size()) - 1;
}
int MediaPlayer::add_script_command(script_handler h)
{
    scriptCommand_.push_back(std::move(h));
    return static_cast<int>(scriptCommand_.size()) - 1;
}

void MediaPlayer::raise(const std::vector<simple_handler>& handlers)
{
    for (const auto& handler : handlers)
    {
        if (handler)
        {
            handler();
        }
    }
}

void MediaPlayer::raise_failed(const std::string& msg)
{
    for (const auto& handler : mediaFailed_)
    {
        if (handler)
        {
            handler(msg);
        }
    }
}

void MediaPlayer::SetSource(std::string uri)
{
    source_ = std::move(uri);
    if (source_.empty())
    {
        state_ = MediaState::Close;
    }
    else
    {
        state_ = MediaState::Open;
    }
    if (backend_ != nullptr)
    {
        backend_->set_source(source_);
    }
    raise(mediaOpened_);
}

void MediaPlayer::Play()
{
    state_ = MediaState::Play;
    if (backend_ != nullptr)
    {
        backend_->play();
    }
    raise(mediaClockChanged_);
}

void MediaPlayer::Pause()
{
    if (canPause_)
    {
        state_ = MediaState::Pause;
        if (backend_ != nullptr)
        {
            backend_->pause();
        }
        raise(mediaClockChanged_);
    }
}

void MediaPlayer::Stop()
{
    state_ = MediaState::Stop;
    position_ = 0.0;
    if (backend_ != nullptr)
    {
        backend_->stop();
    }
    raise(mediaClockChanged_);
}

void MediaPlayer::Close()
{
    state_ = MediaState::Close;
    if (backend_ != nullptr)
    {
        backend_->close();
    }
}

void MediaPlayer::set_position(double ms)
{
    position_ = ms;
    if (backend_ != nullptr)
    {
        backend_->set_position(ms);
    }
}

Freezable* MediaPlayer::create_instance_core() const
{
    // MediaPlayer.cs CreateInstanceCore: a new MediaPlayer, state copied by
    // Freezable::clone() -> clone_core.
    return new MediaPlayer();
}

} // namespace vaml
