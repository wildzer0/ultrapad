// Unit tests for the serial protocol, on an in-memory file system.
#include <cstring>
#include <string>

#include "mem_storage.h"
#include "protocol/events.h"
#include "protocol/protocol.h"
#include "test_util.h"

struct Host : ProtocolHost {
	std::string active         = "vscode-debug";
	bool        remote_test    = false;
	bool        bootloader     = false;
	int         settings_calls = 0;
	int         profiles_calls = 0;
	bool        activate_profile(const char* id, size_t len) override {
		active.assign(id, len);
		return true;
	}
	void        set_remote_test(bool on) override { remote_test = on; }
	void        request_bootloader() override { bootloader = true; }
	void        settings_changed() override { ++settings_calls; }
	void        profiles_changed() override { ++profiles_calls; }
	const char* active_profile_id() override { return active.c_str(); }
};

struct Rig {
	MemStorage   fs;
	Settings     settings;
	ProfileStore store{fs, settings};
	Host         host;
	Protocol     proto{store, settings, fs, host};
	Rig() { store.begin(); }
	std::string ask(const std::string& req) {
		static char  out[kMaxLineLen + 1];
		const size_t n = proto.handle_line(req.data(), req.size(), out, sizeof(out));
		return std::string(out, n);
	}
};

static bool has(const std::string& s, const char* part) {
	return s.find(part) != std::string::npos;
}

static std::string profile_json(const char* id) {
	std::string j = std::string(R"({"id":")") + id + R"(","name":"N","keys":[)";
	for (int i = 0; i < 9; ++i)
		j += std::string(i ? "," : "") + R"({"label":"x"})";
	return j + "]}";
}

static void info_and_list() {
	Rig               r;
	const std::string info = r.ask(R"({"id":1,"cmd":"info"})");
	CHECK(has(info, R"("id":1,"ok":true)"));
	CHECK(has(info, R"("proto":1)"));
	CHECK(has(info, R"("icons":[)"));
	const std::string list = r.ask(R"({"id":2,"cmd":"list"})");
	CHECK(has(list, R"("id":"vscode-debug")"));
	CHECK(has(list, R"("color":"#E5534B")"));
	CHECK(has(list, R"("icon":"bug")"));
}

static void get_returns_the_stored_profile() {
	Rig               r;
	const std::string res = r.ask(R"({"id":3,"cmd":"get","profile":"media"})");
	CHECK(has(res, R"("ok":true)"));
	CHECK(has(res, R"("profile":{"id":"media")"));
	CHECK(has(r.ask(R"({"id":4,"cmd":"get","profile":"nope"})"), R"("error":"not_found")"));
}

static void put_valid_and_invalid() {
	Rig               r;
	const std::string ok = r.ask(R"({"id":5,"cmd":"put","profile":)" + profile_json("mine") + "}");
	CHECK(has(ok, R"("ok":true)"));
	CHECK(r.store.index_of("mine", 4) >= 0);
	CHECK_EQ(r.host.profiles_calls, 1);
	CHECK(r.fs.exists("/settings.json"));  // order persisted

	const std::string bad = r.ask(R"({"id":6,"cmd":"put","profile":{"id":"x","name":"X","keys":[]}})");
	CHECK(has(bad, R"("ok":false)"));
	CHECK(has(bad, R"("error":"validation")"));
	CHECK(has(bad, R"("path":"keys")"));
}

static void delete_and_order() {
	Rig r;
	r.ask(R"({"id":1,"cmd":"put","profile":)" + profile_json("mine") + "}");
	CHECK(has(r.ask(R"({"id":2,"cmd":"delete","profile":"mine"})"), R"("ok":true)"));
	CHECK(has(r.ask(R"({"id":3,"cmd":"delete","profile":"mine"})"), "not_found"));

	std::string ids = "[";
	for (int i = r.store.count() - 1; i >= 0; --i) {
		ids += std::string("\"") + r.store.meta(static_cast<uint8_t>(i)).id + "\"" + (i ? "," : "");
	}
	ids += "]";
	CHECK(has(r.ask(R"({"id":4,"cmd":"order","ids":)" + ids + "}"), R"("ok":true)"));
	CHECK(has(r.ask(R"({"id":5,"cmd":"order","ids":["media"]})"), R"("ok":false)"));
}

static void settings_commands() {
	Rig r;
	CHECK(has(r.ask(R"({"id":1,"cmd":"get_settings"})"), R"("brightness":80)"));
	CHECK(has(r.ask(R"({"id":2,"cmd":"set_settings","settings":{"os":"mac","brightness":50}})"), R"("ok":true)"));
	CHECK(r.settings.os == hidkeys::HostOs::Mac);
	CHECK_EQ(r.settings.brightness, 50);
	CHECK_EQ(r.host.settings_calls, 1);
	CHECK(has(r.ask(R"({"id":3,"cmd":"set_settings","settings":{"brightness":1}})"), R"("error":"validation")"));
}

static void activate_test_bootloader_reset() {
	Rig r;
	CHECK(has(r.ask(R"({"id":1,"cmd":"activate","profile":"media"})"), R"("ok":true)"));
	CHECK(r.host.active == "media");
	CHECK(has(r.ask(R"({"id":2,"cmd":"test","on":true})"), R"("ok":true)"));
	CHECK(r.host.remote_test);
	CHECK(!r.host.bootloader);
	CHECK(has(r.ask(R"({"id":3,"cmd":"bootloader"})"), R"("ok":true)"));
	CHECK(r.host.bootloader);
	r.ask(R"({"id":4,"cmd":"put","profile":)" + profile_json("mine") + "}");
	CHECK(has(r.ask(R"({"id":5,"cmd":"factory_reset"})"), R"("ok":true)"));
	CHECK_EQ(r.store.index_of("mine", 4), -1);
}

static void malformed_requests() {
	Rig r;
	CHECK(has(r.ask("garbage"), R"("error":"bad_request")"));
	CHECK(has(r.ask(R"({"cmd":"info"})"), "id required"));
	CHECK(has(r.ask(R"({"id":9})"), "cmd required"));
	CHECK(has(r.ask(R"({"id":9,"cmd":"zzz"})"), R"("error":"unknown_cmd")"));
	CHECK(has(r.ask(R"({"id":9,"cmd":"get"})"), "bad_request"));
}

static void events_are_formatted() {
	char      buf[128];
	HostEvent e;
	e.kind  = HostEvent::Kind::Key;
	e.index = 4;
	e.down  = true;
	CHECK(format_event(e, buf, sizeof(buf)) > 0);
	CHECK(std::string(buf) == R"({"evt":"key","k":5,"state":"down"})");
	e.kind = HostEvent::Kind::Encoder;
	e.dir  = -1;
	format_event(e, buf, sizeof(buf));
	CHECK(std::string(buf) == R"({"evt":"enc","dir":-1})");
	e.kind = HostEvent::Kind::ProfileChanged;
	std::strcpy(e.id, "media");
	format_event(e, buf, sizeof(buf));
	CHECK(std::string(buf) == R"({"evt":"profile","id":"media"})");
}

int main() {
	info_and_list();
	get_returns_the_stored_profile();
	put_valid_and_invalid();
	delete_and_order();
	settings_commands();
	activate_test_bootloader_reset();
	malformed_requests();
	events_are_formatted();
	return test_failures();
}
