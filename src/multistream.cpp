#include "multistream.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>
#include <util/platform.h>

#include <algorithm>
#include <cctype>
#include <random>

#ifndef _WIN32
#include <sys/stat.h>
#endif

namespace {

bool startsWith(const std::string &s, const char *prefix)
{
	const std::string p(prefix);
	return s.size() > p.size() && std::equal(p.begin(), p.end(), s.begin(), [](char a, char b) {
		       return std::tolower(static_cast<unsigned char>(a)) ==
			      std::tolower(static_cast<unsigned char>(b));
	       });
}

bool cleanText(const std::string &s, size_t max)
{
	if (s.size() > max)
		return false;
	for (unsigned char c : s)
		if (c < 0x20 || c == 0x7f)
			return false;
	return true;
}

// Only this user may read the file that holds stream keys (Windows: the per-user AppData folder already is).
void lockDown(const std::string &path, bool dir)
{
#ifndef _WIN32
	chmod(path.c_str(), dir ? 0700 : 0600);
#else
	(void)path;
	(void)dir;
#endif
}

std::string configFile()
{
	char *dir = obs_module_config_path("");
	if (dir) {
		os_mkdirs(dir);
		lockDown(dir, true);
		bfree(dir);
	}
	char *path = obs_module_config_path("targets.json");
	std::string out = path ? path : "";
	bfree(path);
	return out;
}

} // namespace

Multistream &Multistream::get()
{
	static Multistream instance;
	return instance;
}

bool Multistream::validServer(const std::string &server)
{
	if (!cleanText(server, kMaxServer) || server.find(' ') != std::string::npos)
		return false;
	return startsWith(server, "rtmp://") || startsWith(server, "rtmps://");
}

bool Multistream::validKey(const std::string &key)
{
	if (key.empty() || !cleanText(key, kMaxKey))
		return false;
	return key.find(' ') == std::string::npos;
}

bool Multistream::encrypted(const std::string &server)
{
	if (startsWith(server, "rtmps://"))
		return true;
	const std::string rest = startsWith(server, "rtmp://") ? server.substr(7) : server; // case already checked
	return rest.rfind("127.0.0.1", 0) == 0 || rest.rfind("localhost", 0) == 0 || rest.rfind("[::1]", 0) == 0;
}

std::string Multistream::newId()
{
	static const char hex[] = "0123456789abcdef";
	std::random_device rd;
	std::string id;
	for (int i = 0; i < 16; ++i)
		id += hex[rd() % 16];
	return id;
}

void Multistream::load()
{
	const std::string path = configFile();
	obs_data_t *data = path.empty() ? nullptr : obs_data_create_from_json_file_safe(path.c_str(), "bak");
	std::lock_guard<std::mutex> lock(mutex_);
	targets_.clear();
	if (!data)
		return;
	obs_data_set_default_bool(data, "auto_start", true);
	autoStart_ = obs_data_get_bool(data, "auto_start");
	obs_data_set_default_bool(data, "check_updates", true);
	checkUpdates_ = obs_data_get_bool(data, "check_updates");
	skippedVersion_ = obs_data_get_string(data, "skipped_version");
	if (!cleanText(skippedVersion_, 20))
		skippedVersion_.clear();
	obs_data_array_t *list = obs_data_get_array(data, "targets");
	const size_t count = list ? obs_data_array_count(list) : 0;
	for (size_t i = 0; i < count; ++i) {
		obs_data_t *item = obs_data_array_item(list, i);
		obs_data_set_default_bool(item, "enabled", true);
		obs_data_set_default_int(item, "bitrate", 6000);
		RallyTarget t;
		t.id = obs_data_get_string(item, "id");
		t.name = obs_data_get_string(item, "name");
		t.server = obs_data_get_string(item, "server");
		t.key = obs_data_get_string(item, "key");
		t.enabled = obs_data_get_bool(item, "enabled");
		t.ownEncoder = obs_data_get_bool(item, "own_encoder");
		t.bitrate = std::clamp(static_cast<int>(obs_data_get_int(item, "bitrate")), 500, 50000);
		// A hand-edited or damaged file can't smuggle in odd values: bad fields are cleared, never used.
		if (!cleanText(t.name, kMaxName))
			t.name.clear();
		if (!validServer(t.server))
			t.server.clear();
		if (!validKey(t.key))
			t.key.clear();
		if (t.id.empty())
			t.id = newId();
		targets_.push_back(t);
		obs_data_release(item);
	}
	obs_data_array_release(list);
	obs_data_release(data);
}

void Multistream::save() const
{
	const std::string path = configFile();
	if (path.empty())
		return;
	obs_data_t *data = obs_data_create();
	obs_data_array_t *list = obs_data_array_create();
	{
		std::lock_guard<std::mutex> lock(mutex_);
		obs_data_set_bool(data, "auto_start", autoStart_);
		obs_data_set_bool(data, "check_updates", checkUpdates_);
		obs_data_set_string(data, "skipped_version", skippedVersion_.c_str());
		for (const RallyTarget &t : targets_) {
			obs_data_t *item = obs_data_create();
			obs_data_set_string(item, "id", t.id.c_str());
			obs_data_set_string(item, "name", t.name.c_str());
			obs_data_set_string(item, "server", t.server.c_str());
			obs_data_set_string(item, "key", t.key.c_str());
			obs_data_set_bool(item, "enabled", t.enabled);
			obs_data_set_bool(item, "own_encoder", t.ownEncoder);
			obs_data_set_int(item, "bitrate", t.bitrate);
			obs_data_array_push_back(list, item);
			obs_data_release(item);
		}
	}
	obs_data_set_array(data, "targets", list);
	obs_data_save_json_safe(data, path.c_str(), "tmp", "bak");
	lockDown(path, false);
	lockDown(path + ".bak", false);
	obs_data_array_release(list);
	obs_data_release(data);
}

std::vector<RallyTarget> Multistream::targets() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return targets_;
}

void Multistream::upsert(RallyTarget target)
{
	if (target.id.empty())
		target.id = newId();
	target.bitrate = std::clamp(target.bitrate, 500, 50000);
	if (target.name.size() > kMaxName)
		target.name.resize(kMaxName);
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = std::find_if(targets_.begin(), targets_.end(),
				       [&](const RallyTarget &t) { return t.id == target.id; });
		if (it == targets_.end())
			targets_.push_back(target);
		else
			*it = target;
	}
	save();
}

void Multistream::remove(const std::string &id)
{
	stop(id);
	{
		std::lock_guard<std::mutex> lock(mutex_);
		targets_.erase(std::remove_if(targets_.begin(), targets_.end(),
					      [&](const RallyTarget &t) { return t.id == id; }),
			       targets_.end());
		auto it = running_.find(id);
		if (it != running_.end()) {
			releaseLocked(it->second);
			running_.erase(it);
		}
	}
	save();
}

bool Multistream::autoStart() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return autoStart_;
}

void Multistream::setAutoStart(bool on)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		autoStart_ = on;
	}
	save();
}

bool Multistream::checkUpdates() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return checkUpdates_;
}

void Multistream::setCheckUpdates(bool on)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		checkUpdates_ = on;
	}
	save();
}

std::string Multistream::skippedVersion() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return skippedVersion_;
}

void Multistream::setSkippedVersion(const std::string &version)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		skippedVersion_ = cleanText(version, 20) ? version : std::string();
	}
	save();
}

void Multistream::releaseLocked(Running &r)
{
	if (r.output) {
		signal_handler_t *sh = obs_output_get_signal_handler(r.output);
		signal_handler_disconnect(sh, "start", onStart, r.context);
		signal_handler_disconnect(sh, "stop", onStop, r.context);
		signal_handler_disconnect(sh, "reconnect", onReconnect, r.context);
		signal_handler_disconnect(sh, "reconnect_success", onReconnected, r.context);
		obs_output_release(r.output); // stops it if still running
	}
	obs_service_release(r.service);
	obs_encoder_release(r.video);
	obs_encoder_release(r.audio);
	delete r.context;
	r = Running{};
}

std::string Multistream::start(const std::string &id)
{
	RallyTarget target;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = std::find_if(targets_.begin(), targets_.end(),
				       [&](const RallyTarget &t) { return t.id == id; });
		if (it == targets_.end())
			return "That destination was removed.";
		target = *it;
		auto run = running_.find(id);
		if (run != running_.end()) {
			if (run->second.output && obs_output_active(run->second.output))
				return "";
			releaseLocked(run->second);
		}
	}

	if (!validServer(target.server))
		return "The server must start with rtmp:// or rtmps://.";
	if (!validKey(target.key))
		return "Add a valid stream key for " + target.name + ".";

	Running r;
	const std::string base = "rally-ms-" + target.id;

	if (target.ownEncoder) {
		obs_data_t *vs = obs_data_create();
		obs_data_set_string(vs, "rate_control", "CBR");
		obs_data_set_int(vs, "bitrate", target.bitrate);
		obs_data_set_int(vs, "keyint_sec", 2);
		r.video = obs_video_encoder_create("obs_x264", (base + "-video").c_str(), vs, nullptr);
		obs_data_release(vs);
		obs_data_t *as = obs_data_create();
		obs_data_set_int(as, "bitrate", 160);
		r.audio = obs_audio_encoder_create("ffmpeg_aac", (base + "-audio").c_str(), as, 0, nullptr);
		obs_data_release(as);
		if (r.video)
			obs_encoder_set_video(r.video, obs_get_video());
		if (r.audio)
			obs_encoder_set_audio(r.audio, obs_get_audio());
	} else {
		obs_output_t *main = obs_frontend_get_streaming_output();
		if (main && obs_output_active(main)) {
			r.video = obs_encoder_get_ref(obs_output_get_video_encoder(main));
			r.audio = obs_encoder_get_ref(obs_output_get_audio_encoder(main, 0));
		}
		obs_output_release(main);
		if (!r.video || !r.audio) {
			releaseLocked(r);
			return "Go live in OBS first, or give " + target.name + " its own encoder.";
		}
	}
	if (!r.video || !r.audio) {
		releaseLocked(r);
		return "Couldn't set up an encoder for " + target.name + ".";
	}

	obs_data_t *ss = obs_data_create();
	obs_data_set_string(ss, "server", target.server.c_str());
	obs_data_set_string(ss, "key", target.key.c_str());
	r.service = obs_service_create("rtmp_custom", (base + "-service").c_str(), ss, nullptr);
	obs_data_release(ss);
	r.output = obs_output_create("rtmp_output", (base + "-output").c_str(), nullptr, nullptr);
	if (!r.service || !r.output) {
		releaseLocked(r);
		return "Couldn't create the stream for " + target.name + ".";
	}

	obs_output_set_video_encoder(r.output, r.video);
	obs_output_set_audio_encoder(r.output, r.audio, 0);
	obs_output_set_service(r.output, r.service);
	obs_output_set_reconnect_settings(r.output, 20, 10);

	r.context = new SignalContext{this, target.id};
	signal_handler_t *sh = obs_output_get_signal_handler(r.output);
	signal_handler_connect(sh, "start", onStart, r.context);
	signal_handler_connect(sh, "stop", onStop, r.context);
	signal_handler_connect(sh, "reconnect", onReconnect, r.context);
	signal_handler_connect(sh, "reconnect_success", onReconnected, r.context);

	r.state = TargetState::Starting;
	obs_output_t *output = r.output;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		running_[target.id] = r;
	}
	setState(target.id, TargetState::Starting, "Connecting…");

	if (!obs_output_start(output)) {
		const char *err = obs_output_get_last_error(output);
		const std::string reason = err && *err ? std::string(err) : "Couldn't connect to " + target.name + ".";
		setState(target.id, TargetState::Failed, reason);
		return reason;
	}
	return "";
}

void Multistream::stop(const std::string &id)
{
	obs_output_t *output = nullptr;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = running_.find(id);
		if (it != running_.end() && it->second.output)
			output = obs_output_get_ref(it->second.output);
	}
	if (output) {
		if (obs_output_active(output) || obs_output_reconnecting(output))
			obs_output_stop(output);
		obs_output_release(output);
	}
	setState(id, TargetState::Off, "");
}

std::vector<std::string> Multistream::startEnabled()
{
	std::vector<std::string> problems;
	for (const RallyTarget &t : targets()) {
		if (!t.enabled)
			continue;
		const std::string reason = start(t.id);
		if (!reason.empty())
			problems.push_back(reason);
	}
	return problems;
}

void Multistream::stopAll()
{
	for (const RallyTarget &t : targets())
		stop(t.id);
}

TargetState Multistream::state(const std::string &id) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	auto it = running_.find(id);
	return it == running_.end() ? TargetState::Off : it->second.state;
}

std::string Multistream::message(const std::string &id) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	auto it = running_.find(id);
	return it == running_.end() ? std::string() : it->second.message;
}

void Multistream::setListener(Listener listener)
{
	std::lock_guard<std::mutex> lock(mutex_);
	listener_ = std::move(listener);
}

void Multistream::shutdown()
{
	std::lock_guard<std::mutex> lock(mutex_);
	listener_ = nullptr;
	for (auto &entry : running_)
		releaseLocked(entry.second);
	running_.clear();
}

TargetStats Multistream::stats(const std::string &id)
{
	std::lock_guard<std::mutex> lock(mutex_);
	TargetStats out;
	auto it = running_.find(id);
	if (it == running_.end() || !it->second.output || it->second.state != TargetState::Live)
		return out;
	Running &r = it->second;
	const uint64_t now = os_gettime_ns();
	const uint64_t bytes = obs_output_get_total_bytes(r.output);
	if (r.lastSample && now > r.lastSample && bytes >= r.lastBytes)
		r.kbps = static_cast<int>((bytes - r.lastBytes) * 8ULL * 1000000ULL / (now - r.lastSample));
	r.lastBytes = bytes;
	r.lastSample = now;
	out.kbps = r.kbps;
	out.upSeconds = r.liveSince ? static_cast<long long>((now - r.liveSince) / 1000000000ULL) : 0;
	return out;
}

void Multistream::setMainLive(bool live)
{
	std::lock_guard<std::mutex> lock(mutex_);
	mainSince_ = live ? os_gettime_ns() : 0;
}

bool Multistream::mainLive() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return mainSince_ != 0;
}

long long Multistream::mainUpSeconds() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return mainSince_ ? static_cast<long long>((os_gettime_ns() - mainSince_) / 1000000000ULL) : 0;
}

void Multistream::setState(const std::string &id, TargetState state, const std::string &message)
{
	Listener listener;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		auto it = running_.find(id);
		if (it != running_.end()) {
			if (state == TargetState::Live && it->second.state != TargetState::Live &&
			    it->second.state != TargetState::Reconnecting)
				it->second.liveSince = os_gettime_ns();
			if (state != TargetState::Live) {
				it->second.kbps = 0;
				it->second.lastSample = 0;
			}
			it->second.state = state;
			it->second.message = message;
		}
		listener = listener_;
	}
	if (listener)
		listener(id, state, message);
}

std::string Multistream::stopReason(long long code)
{
	switch (code) {
	case OBS_OUTPUT_SUCCESS:
		return "";
	case OBS_OUTPUT_BAD_PATH:
		return "The server address looks wrong.";
	case OBS_OUTPUT_CONNECT_FAILED:
		return "Couldn't reach the server. Check the address.";
	case OBS_OUTPUT_INVALID_STREAM:
		return "The platform refused the stream key.";
	case OBS_OUTPUT_DISCONNECTED:
		return "Disconnected and couldn't reconnect.";
	case OBS_OUTPUT_UNSUPPORTED:
		return "This server doesn't support the stream settings.";
	case OBS_OUTPUT_ENCODE_ERROR:
		return "The encoder stopped. Try giving this destination its own encoder.";
	default:
		return "The stream stopped unexpectedly.";
	}
}

void Multistream::onStart(void *data, calldata_t *)
{
	auto *ctx = static_cast<SignalContext *>(data);
	ctx->self->setState(ctx->id, TargetState::Live, "Live");
}

void Multistream::onStop(void *data, calldata_t *cd)
{
	auto *ctx = static_cast<SignalContext *>(data);
	const long long code = calldata_int(cd, "code");
	if (code == OBS_OUTPUT_SUCCESS)
		ctx->self->setState(ctx->id, TargetState::Off, "");
	else
		ctx->self->setState(ctx->id, TargetState::Failed, stopReason(code));
}

void Multistream::onReconnect(void *data, calldata_t *)
{
	auto *ctx = static_cast<SignalContext *>(data);
	ctx->self->setState(ctx->id, TargetState::Reconnecting, "Reconnecting…");
}

void Multistream::onReconnected(void *data, calldata_t *)
{
	auto *ctx = static_cast<SignalContext *>(data);
	ctx->self->setState(ctx->id, TargetState::Live, "Live");
}
