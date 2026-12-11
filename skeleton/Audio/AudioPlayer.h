#pragma once
#include <map>
#include <string>

// Audio sencillo con lo que trae Windows (winmm): una música de fondo en bucle y efectos cortos.
// Los archivos (wav o mp3) se buscan en skeleton/Assets/Audio por su nombre, p.ej. "discovery1.mp3"
class AudioPlayer {
public:
	// empieza la música en bucle (si ya había una, la cambia); false si no encuentra el archivo
	static bool playMusic(const std::string& file);
	static void stopMusic();
	// efecto corto; no espera a que acabe. Si ese mismo efecto ya sonaba, vuelve a empezar
	static void playEffect(const std::string& file);
	// cierra la música y todos los efectos abiertos
	static void closeAll();

private:
	static std::string fullPath(const std::string& file);
	static bool s_musicOpen;
	static std::map<std::string, std::string> s_effects;   // archivo -> alias con el que está abierto
};
