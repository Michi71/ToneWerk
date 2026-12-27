// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
// families.h - the entry points of the three engine libraries (each in its own renamed namespace, engine/CMakeLists.txt)
#pragma once

#include "sound_engine.h"

namespace tw::engines
{
std::unique_ptr<SoundEngine> createTinesEngine (const Setup& setup, std::string* error);
int tinesPresetCount();
std::string tinesPresetId (int index);

std::unique_ptr<SoundEngine> createReedsEngine (const Setup& setup, std::string* error);
int reedsPresetCount();
std::string reedsPresetId (int index);

std::unique_ptr<SoundEngine> createHybridEngine (const Setup& setup, std::string* error);
int hybridPresetCount();
std::string hybridPresetId (int index);

// Loads the four .bank files from dir into the runtime buffers. Must be called before the
// first createHybridEngine(). Thread-safe after the first call (idempotent once loaded).
bool loadHybridBanks (const std::string& dir, std::string* error = nullptr);
// Resolves the banks directory (TONEWERK_BANKS_DIR env var, then paths relative to exe),
// then calls loadHybridBanks. executablePath is the full path to the running executable.
void setHybridBanksDir (const std::string& executablePath, std::string* error = nullptr);

std::unique_ptr<SoundEngine> createModalEngine (const Setup& setup, std::string* error);
} // namespace tw::engines
