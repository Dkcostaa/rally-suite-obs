// Unit checks for the input rules that protect stream keys. Build with -DRALLY_SUITE_TESTS=ON.
#include "../src/multistream.hpp"

#include <obs-module.h>

#include <cstdio>
#include <string>

OBS_DECLARE_MODULE()

static int failures = 0;
static void check(bool ok, const char *what)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

int main()
{
	check(Multistream::validServer("rtmps://a.rtmps.youtube.com:443/live2"), "rtmps accepted");
	check(Multistream::validServer("rtmp://live.twitch.tv/app"), "rtmp accepted");
	check(Multistream::validServer("RTMPS://example.com/app"), "scheme is case-insensitive");
	check(!Multistream::validServer("http://example.com/app"), "http refused");
	check(!Multistream::validServer("file:///etc/passwd"), "file refused");
	check(!Multistream::validServer("rtmp://"), "empty host refused");
	check(!Multistream::validServer("rtmp://a b/app"), "spaces refused");
	check(!Multistream::validServer("rtmp://host/app\nrtmp://evil"), "newline refused");
	check(!Multistream::validServer("rtmp://" + std::string(600, 'a')), "overlong server refused");

	check(Multistream::validKey("live_123456_AbCdEf"), "normal key accepted");
	check(!Multistream::validKey(""), "empty key refused");
	check(!Multistream::validKey("abc def"), "space in key refused");
	check(!Multistream::validKey("abc\r\n"), "pasted newline refused");
	check(!Multistream::validKey(std::string(513, 'k')), "overlong key refused");

	check(Multistream::encrypted("rtmps://a.rtmps.youtube.com:443/live2"), "rtmps is encrypted");
	check(!Multistream::encrypted("rtmp://live.twitch.tv/app"), "plain rtmp flagged");
	check(Multistream::encrypted("rtmp://127.0.0.1:1935/live"), "local server not flagged");

	check(Multistream::newId().size() == 16 && Multistream::newId() != Multistream::newId(),
	      "ids are 16 random hex chars");

	std::printf(failures ? "%d validation checks failed\n" : "validation checks passed\n", failures);
	return failures ? 1 : 0;
}
