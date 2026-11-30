// Rally Suite multistream: extra RTMP(S) outputs that go live alongside the main OBS stream.
// Stream keys are kept only in this PC's OBS config folder. Nothing here talks to Rally's servers.
#pragma once

#include <obs.h>

#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>

struct RallyTarget {
	std::string id;
	std::string name;
	std::string server; // rtmp:// or rtmps://
	std::string key;    // never leaves this PC
	bool enabled = true;
	bool ownEncoder = false; // false: share the main stream's encoder (no extra CPU/GPU)
	int bitrate = 6000;      // kbps, only used with ownEncoder
};

enum class TargetState { Off, Starting, Live, Reconnecting, Failed };

struct TargetStats {
	int kbps = 0;            // measured over the last sample, 0 when not live
	long long upSeconds = 0; // since this destination went live
};

class Multistream {
public:
	using Listener = std::function<void(const std::string &id, TargetState state, const std::string &message)>;

	static Multistream &get();

	void load();
	void save() const;

	std::vector<RallyTarget> targets() const;
	void upsert(RallyTarget target);
	void remove(const std::string &id);

	bool autoStart() const;
	void setAutoStart(bool on);

	// Update notice settings: once-a-day check (on by default) and a version the streamer chose to skip.
	bool checkUpdates() const;
	void setCheckUpdates(bool on);
	std::string skippedVersion() const;
	void setSkippedVersion(const std::string &version);

	// Returns an empty string on success, otherwise a short reason to show the streamer.
	std::string start(const std::string &id);
	void stop(const std::string &id);
	std::vector<std::string> startEnabled(); // returns reasons for any that failed
	void stopAll();

	TargetState state(const std::string &id) const;
	std::string message(const std::string &id) const;

	// Called about once a second from the dock to refresh bitrate and uptime.
	TargetStats stats(const std::string &id);

	// The main OBS stream's start time, for the "Live everywhere" timer.
	void setMainLive(bool live);
	long long mainUpSeconds() const;
	bool mainLive() const;

	void setListener(Listener listener);
	void shutdown();

	static bool validServer(const std::string &server);
	// Keys: 1-512 visible characters, no spaces or control characters (a pasted newline would break the stream).
	static bool validKey(const std::string &key);
	// rtmps://, or a server on this computer. Plain rtmp:// sends the key unencrypted.
	static bool encrypted(const std::string &server);
	static const size_t kMaxName = 40, kMaxServer = 512, kMaxKey = 512;
	static std::string newId();

private:
	Multistream() = default;

	struct SignalContext {
		Multistream *self;
		std::string id;
	};

	struct Running {
		obs_output_t *output = nullptr;
		obs_service_t *service = nullptr;
		obs_encoder_t *video = nullptr;
		obs_encoder_t *audio = nullptr;
		SignalContext *context = nullptr;
		TargetState state = TargetState::Off;
		std::string message;
		uint64_t liveSince = 0; // os_gettime_ns when it went live
		uint64_t lastBytes = 0;
		uint64_t lastSample = 0;
		int kbps = 0;
	};

	void releaseLocked(Running &r);
	void setState(const std::string &id, TargetState state, const std::string &message);
	static void onStart(void *data, calldata_t *cd);
	static void onStop(void *data, calldata_t *cd);
	static void onReconnect(void *data, calldata_t *cd);
	static void onReconnected(void *data, calldata_t *cd);
	static std::string stopReason(long long code);

	mutable std::mutex mutex_;
	std::vector<RallyTarget> targets_;
	std::map<std::string, Running> running_;
	bool autoStart_ = true;
	bool checkUpdates_ = true;
	std::string skippedVersion_;
	uint64_t mainSince_ = 0;
	Listener listener_;
};
