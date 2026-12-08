#pragma once
#include "ForceGenerators/SpringForceGenerator.h"

// goma elástica: como un muelle, pero solo tira cuando está estirada; floja no empuja
class RubberBandForceGenerator : public SpringForceGenerator
{
public:
	RubberBandForceGenerator(Particle* a, Particle* b, float k, float restLength, float damping)
		: SpringForceGenerator(a, b, k, restLength, damping) {
	}

	void updateForce(Particle* p, double dt) override {
		float length = (getA()->getPos() - getB()->getPos()).magnitude();
		if (length <= getRestLength()) return;   // floja: no hace nada
		SpringForceGenerator::updateForce(p, dt);
	}
};