#include "AudioPlayer.h"

#include <iostream>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX   // si no, windows.h define min y max y rompe std::min
#endif
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")   // librería de audio de Windows: así no hay que tocar el proyecto

bool AudioPlayer::s_musicOpen = false;
std::map<std::string, std::string> AudioPlayer::s_effects;

// el exe está en bin/, los sonidos en skeleton/Assets/Audio; si no, se prueba desde la carpeta actual
std::string AudioPlayer::fullPath(const std::string& file) {
	char exePath[MAX_PATH];
	GetModuleFileNameA(nullptr, exePath, MAX_PATH);
	std::string dir(exePath);
	dir = dir.substr(0, dir.find_last_of("\\/"));

	std::string path = dir + "\\..\\skeleton\\Assets\\Audio\\" + file;
	if (GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES) return path;
	return "Assets\\Audio\\" + file;   // al ejecutarlo desde la carpeta skeleton
}

bool AudioPlayer::playMusic(const std::string& file) {
	stopMusic();
	// MCI con "mpegvideo" abre wav y mp3, deja repetir en bucle y bajar el volumen (0 a 1000)
	std::string open = "open \"" + fullPath(file) + "\" type mpegvideo alias music";
	if (mciSendStringA(open.c_str(), nullptr, 0, nullptr) != 0) return false;
	s_musicOpen = true;
	mciSendStringA("setaudio music volume to 250", nullptr, 0, nullptr);
	mciSendStringA("play music repeat", nullptr, 0, nullptr);
	return true;
}

void AudioPlayer::stopMusic() {
	if (!s_musicOpen) return;
	mciSendStringA("stop music", nullptr, 0, nullptr);
	mciSendStringA("close music", nullptr, 0, nullptr);
	s_musicOpen = false;
}

// PlaySound solo vale para wav, así que los efectos también van por MCI:
// cada archivo se abre la primera vez con su propio alias y luego solo se rebobina y se toca
void AudioPlayer::playEffect(const std::string& file) {
	auto found = s_effects.find(file);
	if (found == s_effects.end()) {
		std::string alias = "fx" + std::to_string(s_effects.size());
		std::string open = "open \"" + fullPath(file) + "\" type mpegvideo alias " + alias;
		if (mciSendStringA(open.c_str(), nullptr, 0, nullptr) != 0) {
			std::cout << "No se ha podido abrir el sonido " << file << "\n";
			return;
		}
		found = s_effects.insert(std::make_pair(file, alias)).first;
	}
	// "from 0": empieza desde el principio aunque ya hubiera sonado; sin "wait" no se espera a que acabe
	std::string play = "play " + found->second + " from 0";
	mciSendStringA(play.c_str(), nullptr, 0, nullptr);
}

void AudioPlayer::closeAll() {
	stopMusic();
	for (auto& effect : s_effects) {
		std::string close = "close " + effect.second;
		mciSendStringA(close.c_str(), nullptr, 0, nullptr);
	}
	s_effects.clear();
}
