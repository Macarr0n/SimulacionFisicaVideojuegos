#pragma once
#include "ForceGenerators/ForceGenerator.h"

// muelle entre una bola y un punto fijo
// con longitud natural 0 tira siempre hacia el punto (la base del juego); con más, la bola cuelga a esa distancia
class AnchoredSpringForceGenerator : public ForceGenerator
{
public:
	AnchoredSpringForceGenerator(Particle* p, Vector3D anchor, float k, float damping, float restLength = 0.f)
		: m_particle(p), m_anchor(anchor), m_k(k), m_damping(damping), m_restLength(restLength) {
	}

	void updateForce(Particle* p, double dt) override {
		if (p != m_particle) return;   // solo afecta a su bola

		// amortiguación: frena la velocidad de la bola para que no se quede rebotando
		Vector3D force = p->getVel() * (-m_damping);

		// Hooke: F = k * (L - L0), hacia el punto fijo si está estirado y al revés si está comprimido
		Vector3D d = m_anchor - p->getPos();
		float length = d.magnitude();
		if (length > 0.0001f) {
			force += d * (m_k * (length - m_restLength) / length);
		}
		p->addForce(force);
	}

	void setK(float k) { m_k = k; }
	void setDamping(float damping) { m_damping = damping; }

private:
	Particle* m_particle;
	Vector3D m_anchor;     // punto fijo
	float m_k;             // dureza
	float m_damping;       // amortiguación
	float m_restLength;    // longitud natural
};