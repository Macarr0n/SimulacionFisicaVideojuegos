#pragma once
#include "ForceGenerators/SpringForceGenerator.h"
#include "RenderUtils.hpp"
#include <cmath>

// dibujo de una hebra: una fila de bolitas entre sus dos extremos
// el color dice cómo trabaja el muelle: rojo si está estirado, azul si está comprimido
class Strand
{
public:
	// hebra entre dos bolas (un muelle normal)
	// beadRadius: tamaño de las bolitas, más pequeñas si las hebras son cortas
	explicit Strand(SpringForceGenerator* spring, float beadRadius = 0.3f)
		: m_a(spring->getA()), m_b(spring->getB()), m_restLength(spring->getRestLength()) {
		createBeads(beadRadius);
	}

	// hebra entre un punto fijo y una bola (un muelle anclado)
	Strand(Vector3D anchor, const Particle* p, float restLength, float beadRadius = 0.3f)
		: m_a(nullptr), m_b(p), m_anchor(anchor), m_restLength(restLength) {
		createBeads(beadRadius);
	}

	~Strand() {
		for (int i = 0; i < BEADS; i++) {
			m_beads[i]->release();
		}
	}

	// color cuando no está ni estirada ni comprimida (de ahí sale hacia el rojo o el azul)
	void setNeutralColor(const Vector4& color) { m_neutral = color; }

	// el render item apunta a m_beadTr, así que no se puede copiar
	Strand(const Strand&) = delete;
	Strand& operator=(const Strand&) = delete;

	// recoloca las bolitas entre los dos extremos y les pone el color según lo estirada que esté
	void update() {
		// si no hay primera bola, la hebra sale del punto fijo
		Vector3D a = m_anchor;
		if (m_a != nullptr) a = m_a->getPos();
		Vector3D b = m_b->getPos();

		for (int i = 0; i < BEADS; i++) {
			float t = float(i + 1) / float(BEADS + 1);   // repartidas entre los dos extremos, sin tocarlos
			m_beadTr[i].p = a + (b - a) * t;
		}

		// cuánto ha cambiado respecto a su longitud natural (0.1 = un 10 % más larga)
		float stretch = 0.f;
		if (m_restLength > 0.f) stretch = ((b - a).magnitude() - m_restLength) / m_restLength;

		// con un 10 % ya sale el color del todo
		float amount = std::fabs(stretch) * 10.f;
		if (amount > 1.f) amount = 1.f;

		Vector4 target = Vector4(1.f, 0.2f, 0.2f, 1.f);              // estirada: roja
		if (stretch < 0.f) target = Vector4(0.2f, 0.4f, 1.f, 1.f);   // comprimida: azul

		// mezcla entre el color neutro y el de la tensión
		Vector4 color(m_neutral.x + (target.x - m_neutral.x) * amount,
			m_neutral.y + (target.y - m_neutral.y) * amount,
			m_neutral.z + (target.z - m_neutral.z) * amount, 1.f);
		for (int i = 0; i < BEADS; i++) {
			m_beads[i]->color = color;
		}
	}

private:
	static const int BEADS = 15;   // bolitas por hebra

	const Particle* m_a;     // primera bola, o nullptr si la hebra sale de un punto fijo
	const Particle* m_b;
	Vector3D m_anchor;       // el punto fijo, si lo hay
	float m_restLength;
	physx::PxTransform m_beadTr[BEADS];
	RenderItem* m_beads[BEADS];
	Vector4 m_neutral = Vector4(0.9f, 0.9f, 0.85f, 1.f);   // color en reposo

	void createBeads(float beadRadius) {
		for (int i = 0; i < BEADS; i++) {
			m_beadTr[i] = physx::PxTransform(physx::PxVec3(0.f, 0.f, 0.f));
			m_beads[i] = new RenderItem(CreateShape(physx::PxSphereGeometry(beadRadius)), &m_beadTr[i], Vector4(1.f, 1.f, 1.f, 1.f));
		}
		update();
	}
};