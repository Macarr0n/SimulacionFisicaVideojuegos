#pragma once
#include "ForceGenerators/SpringForceGenerator.h"
#include "RenderUtils.hpp"
#include <random>
#include <vector>

// bola suelta que anda por las hebras de la estructura
// no es una partícula, no pesa ni empuja los muelles, solo se dibuja encima de la hebra
class Walker
{
public:
	// empieza en un punto al azar de la hebra
	Walker(SpringForceGenerator* strand, float radius, float speed, std::mt19937& random)
		: m_from(strand->getA()), m_to(strand->getB()), m_speed(speed) {
		std::uniform_real_distribution<float> t(0.f, 1.f);
		m_t = t(random);
		m_tr = physx::PxTransform(getPos());
		m_render = new RenderItem(CreateShape(physx::PxSphereGeometry(radius)), &m_tr, m_normalColor);
	}

	~Walker() {
		m_render->release();
	}

	// el render item apunta a m_tr, así que no se puede copiar
	Walker(const Walker&) = delete;
	Walker& operator=(const Walker&) = delete;

	// avanza por su hebra; al llegar a una bola sigue por otra hebra de esa bola elegida al azar
	void update(double dt, const std::vector<SpringForceGenerator*>& strands, std::mt19937& random) {
		float length = (m_to->getPos() - m_from->getPos()).magnitude();
		if (length > 0.0001f) m_t += m_speed * static_cast<float>(dt) / length;

		if (m_t >= 1.f) {
			chooseNextStrand(strands, random);
			m_t = 0.f;
		}
		m_tr.p = getPos();
	}

	// donde está ahora
	Vector3D getPos() const {
		return m_from->getPos() + (m_to->getPos() - m_from->getPos()) * m_t;
	}

	// se pinta de otro color cuando la cámara le apunta
	void setTargeted(bool targeted) {
		if (targeted) m_render->color = m_targetColor;
		else m_render->color = m_normalColor;
	}

private:
	const Particle* m_from;   // bola de la que sale
	const Particle* m_to;     // bola a la que va
	float m_t = 0.f;          // 0 en m_from, 1 en m_to
	float m_speed;            // m/s
	physx::PxTransform m_tr;
	RenderItem* m_render;
	const Vector4 m_normalColor = Vector4(0.55f, 0.55f, 0.58f, 1.f);   // más clara que las bolas colocadas
	const Vector4 m_targetColor = Vector4(1.f, 0.85f, 0.1f, 1.f);   // amarilla: la que cogerías

	// ha llegado a m_to, elige al azar una de las hebras que salen de ella
	// la que acaba de recorrer solo vale si no hay otra, para que no vaya y vuelva
	void chooseNextStrand(const std::vector<SpringForceGenerator*>& strands, std::mt19937& random) {
		const Particle* node = m_to;
		std::vector<const Particle*> options;
		for (SpringForceGenerator* s : strands) {
			const Particle* other = nullptr;
			if (s->getA() == node) other = s->getB();
			else if (s->getB() == node) other = s->getA();
			if (other != nullptr && other != m_from) options.push_back(other);
		}

		if (options.empty()) {
			// sin salida: se da la vuelta
			m_to = m_from;
		}
		else {
			std::uniform_int_distribution<int> pick(0, static_cast<int>(options.size()) - 1);
			m_to = options[pick(random)];
		}
		m_from = node;
	}
};
