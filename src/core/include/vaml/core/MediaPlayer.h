// VAML MediaPlayer — WPF MediaPlayer (Media/MediaPlayer.cs) translation.
//
// Observable contract preserved (state, transport Play/Pause/Stop/Close, and the
// seven CLR events). The decoding/clock *mechanism* (Media Foundation,
// MediaPlayerState, COM, internal dispatcher marshaling) is stripped per the
// translation contract; playback is delegated to a host-injectable MediaBackend
// seam — the media analog of the host-injectable scheduler seam.
//
// S1591 closure (D7 + MediaElement.OnRender): the former MediaPlayer MINIMAL
//   REAL marker is retired; the surface below is the real transport/event contract.
#pragma once

#include "vaml/core/Media3D.h" // Animatable : Freezable (Media3D.h)

#include <functional>
#include <string>
#include <vector>

namespace vaml {

// WPF MediaState enum (MediaPlayer.cs).
enum class MediaState
{
    Close = 0,
    Open = 1,
    Play = 2,
    Pause = 3,
    Stop = 4,
};

// Host-injectable playback backend seam. WPF delegates to MediaPlayerState
// (Media Foundation); here a backend object supplies the mechanism. Default
// member bodies are inert so a MediaPlayer remains observable with no backend.
class MediaBackend
{
public:
    virtual ~MediaBackend() = default;
    virtual void play() {}
    virtual void pause() {}
    virtual void stop() {}
    virtual void close() {}
    virtual void set_source(const std::string& /*uri*/) {}
    virtual void set_position(double /*ms*/) {}
    virtual void set_volume(double /*v*/) {}
};

// WPF MediaPlayer : Animatable, IMediaPlayer (MediaPlayer.cs:600).
class VAML_CORE_EXPORT MediaPlayer : public Animatable
{
public:
    MediaPlayer();
    ~MediaPlayer() override;

    // --- CLR events (MediaPlayer.cs) ---
    using simple_handler = std::function<void()>;
    using exception_handler = std::function<void(const std::string&)>;
    using script_handler = std::function<void(const std::string&, const std::string&)>;

    int add_media_opened(simple_handler h);      // MediaOpened
    int add_media_ended(simple_handler h);       // MediaEnded
    int add_buffering_started(simple_handler h); // BufferingStarted
    int add_buffering_ended(simple_handler h);   // BufferingEnded
    int add_media_failed(exception_handler h);   // MediaFailed
    int add_media_clock_changed(simple_handler h); // MediaClockChanged
    int add_script_command(script_handler h);    // ScriptCommand

    // --- transport (MediaPlayer.cs:451 Play / 462 Pause / Stop / Close) ---
    void Play();
    void Pause();
    void Stop();
    void Close();

    // --- state (MediaPlayer.cs properties) ---
    [[nodiscard]] const std::string& source() const noexcept { return source_; }
    void SetSource(std::string uri); // MediaPlayer.cs:591 SetSource

    [[nodiscard]] MediaState state() const noexcept { return state_; }
    [[nodiscard]] bool is_buffering() const noexcept { return isBuffering_; }
    [[nodiscard]] double position() const noexcept { return position_; }
    void set_position(double ms);
    [[nodiscard]] double speed_ratio() const noexcept { return speedRatio_; }
    void set_speed_ratio(double r) noexcept { speedRatio_ = r; }
    [[nodiscard]] double volume() const noexcept { return volume_; }
    void set_volume(double v) noexcept { volume_ = v; }
    [[nodiscard]] double balance() const noexcept { return balance_; }
    void set_balance(double b) noexcept { balance_ = b; }
    [[nodiscard]] bool is_muted() const noexcept { return isMuted_; }
    void set_is_muted(bool m) noexcept { isMuted_ = m; }
    [[nodiscard]] bool scrubbing_enabled() const noexcept { return scrubbingEnabled_; }
    void set_scrubbing_enabled(bool s) noexcept { scrubbingEnabled_ = s; }
    [[nodiscard]] int natural_video_width() const noexcept { return naturalVideoWidth_; }
    [[nodiscard]] int natural_video_height() const noexcept { return naturalVideoHeight_; }
    [[nodiscard]] double natural_duration_ms() const noexcept { return naturalDuration_; }
    [[nodiscard]] bool has_audio() const noexcept { return hasAudio_; }
    [[nodiscard]] bool has_video() const noexcept { return hasVideo_; }
    [[nodiscard]] bool can_pause() const noexcept { return canPause_; }
    [[nodiscard]] double download_progress() const noexcept { return downloadProgress_; }
    [[nodiscard]] double buffering_progress() const noexcept { return bufferingProgress_; }

    // host-injectable playback backend seam (Media Foundation analog).
    void set_backend(MediaBackend* backend) noexcept { backend_ = backend; }

protected:
    // MediaPlayer.cs CreateInstanceCore override (Freezable clone support).
    [[nodiscard]] Freezable* create_instance_core() const override;

private:
    void raise(const std::vector<simple_handler>& handlers);
    void raise_failed(const std::string& msg);

    std::string source_;
    MediaState state_ = MediaState::Close;
    bool isBuffering_ = false;
    double position_ = 0.0;
    double speedRatio_ = 1.0;
    double volume_ = 0.5;
    double balance_ = 0.0;
    bool isMuted_ = false;
    bool scrubbingEnabled_ = false;
    int naturalVideoWidth_ = 0;
    int naturalVideoHeight_ = 0;
    double naturalDuration_ = 0.0;
    bool hasAudio_ = false;
    bool hasVideo_ = false;
    bool canPause_ = true;
    double downloadProgress_ = 0.0;
    double bufferingProgress_ = 0.0;
    MediaBackend* backend_ = nullptr;

    std::vector<simple_handler> mediaOpened_;
    std::vector<simple_handler> mediaEnded_;
    std::vector<simple_handler> bufferingStarted_;
    std::vector<simple_handler> bufferingEnded_;
    std::vector<simple_handler> mediaClockChanged_;
    std::vector<exception_handler> mediaFailed_;
    std::vector<script_handler> scriptCommand_;
};

} // namespace vaml
