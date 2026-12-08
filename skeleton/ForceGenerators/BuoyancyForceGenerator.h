#pragma once
#include "ForceGenerators/ForceGenerator.h"

// empuje de un líquido sobre un cubo (Arquímedes): E = g * densidad del líquido * volumen sumergido
// y un rozamiento con el líquido, más fuerte cuanto más viscoso
class BuoyancyForceGenerator : public ForceGenerator
{
public:
	BuoyancyForceGenerator(float surfaceHeight, float height, float volume, float liquidDensity, float drag)
		: m_surfaceHeight(surfaceHeight), m_height(height), m_volume(volume), m_liquidDensity(liquidDensity), m_drag(drag) {
	}

	void updateForce(Particle* p, double dt) override {
		float h = p->getPos().y;     // centro del cubo
		float h0 = m_surfaceHeight;  // superficie del líquido

		// qué parte del cubo está dentro del líquido: 0 nada, 1 entero
		float immersed = 0.f;
		if (h - h0 > m_height * 0.5f) {
			immersed = 0.f;                          // entero por encima
		}
		else if (h0 - h > m_height * 0.5f) {
			immersed = 1.f;                          // entero por debajo
		}
		else {
			immersed = (h0 - h) / m_height + 0.5f;   // en parte
		}

		// el empuje es el peso del líquido que desaloja, hacia arriba
		Vector3D force(0.f, m_liquidDensity * m_volume * immersed * 9.8f, 0.f);

		// rozamiento con el líquido (como el k1 del viento con el aire quieto) en cuanto lo toca
		if (immersed > 0.f) {
			force += p->getVel() * (-m_drag);
		}

		p->addForce(force);
	}

	// el cubo ha cambiado de tamaño
	void setSize(float height, float volume) {
		m_height = height;
		m_volume = volume;
	}

	void setLiquid(float density, float drag) {
		m_liquidDensity = density;
		m_drag = drag;
	}

private:
	float m_surfaceHeight;   // altura de la superficie (h0)
	float m_height;          // lado del cubo
	float m_volume;          // volumen del cubo
	float m_liquidDensity;   // kg/m3 (agua: 1000)
	float m_drag;            // rozamiento con el líquido
};