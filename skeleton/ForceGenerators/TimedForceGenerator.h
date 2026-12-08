#pragma once
#include "ForceGenerators/ForceGenerator.h"

// fuerza constante que solo actúa un rato después de start(): un empujón
class TimedForceGenerator : public ForceGenerator
{
public:
	TimedForceGenerator(Vector3D force, double duration) : m_force(force), m_duration(duration) {}

	// empieza a empujar durante m_duration segundos
	void start() { m_timeLeft = m_duration; }

	// en cada paso de la simulación: va gastando el tiempo que le queda
	void update(double dt) override {
		if (m_timeLeft > 0.0) m_timeLeft -= dt;
	}

	void updateForce(Particle* p, double dt) override {
		if (m_timeLeft > 0.0) p->addForce(m_force);
	}

private:
	Vector3D m_force;
	double m_duration;        // segundos que dura el empujón
	double m_timeLeft = 0.0;  // segundos que le quedan
};