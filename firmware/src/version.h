/**
 * @file version.h
 * @brief Firmware and protocol versions.
 *
 * kProto must be increased on every change of the serial protocol (SPEC.md 7),
 * together with the web app and tools/ (CLAUDE.md rule).
 */
#pragma once

constexpr const char* kDeviceName = "Macropad";
constexpr const char* kFwVersion  = "1.14.2";
constexpr int         kProto      = 15;
