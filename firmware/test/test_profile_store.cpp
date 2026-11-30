// Unit tests for Settings and ProfileStore on an in-memory file system.
#include <cstring>
#include <string>

#include "mem_storage.h"
#include "storage/profile_store.h"
#include "test_util.h"

static std::string simple_profile(const char* id, const char* name = "P") {
	std::string j = std::string(R"({"id":")") + id + R"(","name":")" + name + R"(","keys":[)";
	for (int i = 0; i < 9; ++i)
		j += std::string(i ? "," : "") + R"({"label":"x"})";
	return j + "]}";
}

static void first_boot_installs_defaults() {
	MemStorage   fs;
	Settings     s;
	ProfileStore ps(fs, s);
	ps.begin();
	CHECK_EQ(ps.count(), kDefaultProfileCount);
	CHECK(ps.count() >= 5);
	CHECK_EQ(s.norder, ps.count());
	CHECK(s.dirty);
	Profile p;
	CHECK(ps.load(0, &p));
}

static void put_get_delete_roundtrip() {
	MemStorage   fs;
	Settings     s;
	ProfileStore ps(fs, s);
	ps.begin();
	const unsigned    n0 = ps.count();
	ParseError        e;
	const std::string j = simple_profile("mine", "Mine");
	CHECK(ps.put(j.data(), j.size(), &e));
	CHECK_EQ(ps.count(), n0 + 1);
	CHECK_EQ(ps.index_of("mine", 4), static_cast<int>(n0));
	char buf[4096];
	CHECK_EQ(ps.get_raw("mine", buf, sizeof(buf)), static_cast<int>(j.size()));
	// replace keeps the position
	const std::string j2 = simple_profile("mine", "Renamed");
	CHECK(ps.put(j2.data(), j2.size(), &e));
	CHECK_EQ(ps.count(), n0 + 1);
	CHECK(std::strcmp(ps.meta(n0).name, "Renamed") == 0);
	CHECK(ps.remove("mine", 4));
	CHECK_EQ(ps.count(), n0);
	CHECK_EQ(ps.index_of("mine", 4), -1);
}

static void invalid_profile_is_rejected_and_not_stored() {
	MemStorage   fs;
	Settings     s;
	ProfileStore ps(fs, s);
	ps.begin();
	ParseError  e;
	const char* bad = R"({"id":"bad","name":"B","keys":[]})";
	CHECK(!ps.put(bad, std::strlen(bad), &e));
	CHECK(std::strcmp(e.path, "keys") == 0);
	CHECK(!fs.exists("/profiles/bad.json"));
}

static void limit_of_16_profiles() {
	MemStorage   fs;
	Settings     s;
	ProfileStore ps(fs, s);
	ps.begin();
	ParseError e;
	int        added = 0;
	for (int i = 0; i < 20; ++i) {
		const std::string j = simple_profile(("p" + std::to_string(i)).c_str());
		if (ps.put(j.data(), j.size(), &e)) ++added;
	}
	CHECK_EQ(ps.count(), limits::kMaxProfiles);
	CHECK_EQ(added, static_cast<int>(limits::kMaxProfiles - kDefaultProfileCount));
}

static void write_failure_is_reported() {
	MemStorage   fs;
	Settings     s;
	ProfileStore ps(fs, s);
	ps.begin();
	fs.fail_writes = true;
	ParseError        e;
	const std::string j = simple_profile("x");
	CHECK(!ps.put(j.data(), j.size(), &e));
	CHECK(std::strstr(e.msg, "storage") != nullptr);
}

static void cannot_delete_last_profile() {
	MemStorage   fs;
	Settings     s;
	ProfileStore ps(fs, s);
	ps.begin();
	while (ps.count() > 1)
		CHECK(ps.remove(ps.meta(0).id, std::strlen(ps.meta(0).id)));
	CHECK(!ps.remove(ps.meta(0).id, std::strlen(ps.meta(0).id)));
	CHECK_EQ(ps.count(), 1);
}

static void reorder() {
	MemStorage   fs;
	Settings     s;
	ProfileStore ps(fs, s);
	ps.begin();
	char      ids[limits::kMaxProfiles][limits::kIdMax + 1] = {};
	const int n                                             = ps.count();
	for (int i = 0; i < n; ++i)
		std::strcpy(ids[i], ps.meta(n - 1 - i).id);  // reversed
	const std::string first = ids[0];
	CHECK(ps.set_order(ids, static_cast<uint8_t>(n)));
	CHECK(first == ps.meta(0).id);
	std::strcpy(ids[1], ids[0]);  // duplicate
	CHECK(!ps.set_order(ids, static_cast<uint8_t>(n)));
	CHECK(!ps.set_order(ids, 2));  // wrong count
}

static void order_survives_reboot() {
	MemStorage fs;
	Settings   s;
	{
		ProfileStore ps(fs, s);
		ps.begin();
		char      ids[limits::kMaxProfiles][limits::kIdMax + 1] = {};
		const int n                                             = ps.count();
		for (int i = 0; i < n; ++i)
			std::strcpy(ids[i], ps.meta(n - 1 - i).id);
		CHECK(ps.set_order(ids, static_cast<uint8_t>(n)));
		std::strcpy(s.active, ids[2]);
		CHECK(settings_save(fs, &s));
	}
	Settings s2;
	settings_load(fs, &s2);
	ProfileStore ps2(fs, s2);
	ps2.begin();
	CHECK(std::strcmp(ps2.meta(0).id, s.order[0]) == 0);
	CHECK(std::strcmp(s2.active, s.active) == 0);
	CHECK(!s2.dirty);
}

static void factory_reset_restores_defaults() {
	MemStorage   fs;
	Settings     s;
	ProfileStore ps(fs, s);
	ps.begin();
	ParseError        e;
	const std::string j = simple_profile("extra");
	CHECK(ps.put(j.data(), j.size(), &e));
	CHECK(ps.factory_reset());
	CHECK_EQ(ps.count(), kDefaultProfileCount);
	CHECK_EQ(ps.index_of("extra", 5), -1);
}

static void settings_json_roundtrip_and_validation() {
	Settings s;
	s.os         = hidkeys::HostOs::Mac;
	s.layout     = Layout::ItWin;
	s.brightness = 40;
	std::strcpy(s.active, "media");
	char      buf[512];
	const int n = settings_to_json(s, buf, sizeof(buf));
	CHECK(n > 0);
	Settings t;
	CHECK(settings_apply_json(&t, buf, static_cast<size_t>(n), true, nullptr, 0));
	CHECK(t.os == hidkeys::HostOs::Mac);
	CHECK(t.layout == Layout::ItWin);
	CHECK_EQ(t.brightness, 40);
	CHECK(std::strcmp(t.active, "media") == 0);

	char        err[64];
	const char* bad = R"({"brightness":1000})";
	CHECK(!settings_apply_json(&t, bad, std::strlen(bad), false, err, sizeof(err)));
	CHECK_EQ(t.brightness, 40);  // unchanged on failure
	const char* part = R"({"os":"linux"})";
	CHECK(settings_apply_json(&t, part, std::strlen(part), false, err, sizeof(err)));
	CHECK(t.os == hidkeys::HostOs::Linux);
	CHECK_EQ(t.brightness, 40);  // partial update leaves other fields
}

int main() {
	first_boot_installs_defaults();
	put_get_delete_roundtrip();
	invalid_profile_is_rejected_and_not_stored();
	limit_of_16_profiles();
	write_failure_is_reported();
	cannot_delete_last_profile();
	reorder();
	order_survives_reboot();
	factory_reset_restores_defaults();
	settings_json_roundtrip_and_validation();
	return test_failures();
}
