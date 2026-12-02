/**
 * @file protocol.h
 * @brief Serial protocol (CDC): one JSON request line -> one JSON response line.
 *
 * Implements SPEC.md section 7. Pure logic: it talks to the rest of the firmware
 * through ProfileStore, Settings and ProtocolHost, so it is unit-tested on the PC
 * (test/test_protocol.cpp) and driven by tools/ on the real device.
 *
 * WHERE TO TOUCH: to add a command
 *   1. add a handler method and a branch in Protocol::handle_line (protocol.cpp),
 *   2. document it in SPEC.md section 7 and bump kProto (version.h) if it is not
 *      backward compatible,
 *   3. add a case to test/test_protocol.cpp, then support it in tools/ and webapp/.
 */
#pragma once

#include <cstddef>

#include "protocol/json_writer.h"
#include "storage/icon_store.h"
#include "storage/json_view.h"
#include "storage/profile_store.h"
#include "storage/settings.h"

/** What the protocol needs from the rest of the application. */
class ProtocolHost {
public:
    virtual ~ProtocolHost() = default;
    /** Make profile `id` the active one. @return false if it does not exist. */
    virtual bool activate_profile(const char* id, size_t len) = 0;
    /** Remote test mode: the pad reports events but sends no HID. */
    virtual void set_remote_test(bool enabled) = 0;
    /** Reboot into the USB bootloader after the reply has been flushed. */
    virtual void request_bootloader() = 0;
    /** Settings were changed through the protocol (apply and persist them). */
    virtual void settings_changed() = 0;
    /** Profiles were added, replaced, deleted, reordered or reset through the protocol. */
    virtual void profiles_changed() = 0;
    /** Id of the currently active profile. */
    virtual const char* active_profile_id() = 0;
};

constexpr size_t kMaxLineLen = 4608;  ///< longest request/response line, in bytes

class Protocol {
public:
    /** `icons` may be null (a build without the icon region): the icon commands then answer "failed". */
    Protocol(ProfileStore& store, Settings& settings, Storage& storage, ProtocolHost& host,
             icons::IconStore* icons = nullptr)
        : store_(store), settings_(settings), fs_(storage), host_(host), icons_(icons) {}

    /**
   * Handle one request line.
   * @param line,len  request without the trailing newline
   * @param out,cap   response buffer (use kMaxLineLen + 1)
   * @return response length (without newline); never 0 for a non-empty request
   */
    size_t handle_line(const char* line, size_t len, char* out, size_t cap);

private:
    ProfileStore&     store_;
    Settings&         settings_;
    Storage&          fs_;
    ProtocolHost&     host_;
    icons::IconStore* icons_;

    void handle_icon(const char* cmd, const JsonView& request, long id, JsonWriter& writer);
};
