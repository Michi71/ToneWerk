// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
// families.h - the entry points of the engine libraries (each in its own namespace, engine/CMakeLists.txt)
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


std::unique_ptr<SoundEngine> createModalEngine (const Setup& setup, std::string* error);

std::unique_ptr<SoundEngine> createLaEngine (const Setup& setup, std::string* error);
int laPresetCount();
std::string laPresetId (int index);
} // namespace tw::engines
