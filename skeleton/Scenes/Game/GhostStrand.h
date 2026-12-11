#pragma once
#include "RenderUtils.hpp"

// hebra fantasma: unas pocas bolitas entre dos puntos, para ver las uniones que tendrá la bola antes de soltarla
// no es un muelle, solo un dibujo; cuando no se usa se esconde muy por debajo del suelo
class GhostStrand
{
public:
	explicit GhostStrand(float beadRadius) {
		for (int i = 0; i < BEADS; i++) {
			m_beadTr[i] = physx::PxTransform(physx::PxVec3(0.f, m_hiddenY, 0.f));
			m_beads[i] = new RenderItem(CreateShape(physx::PxSphereGeometry(beadRadius)), &m_beadTr[i], m_color);
		}
	}

	~GhostStrand() {
		for (int i = 0; i < BEADS; i++) {
			m_beads[i]->release();
		}
	}

	// el render item apunta a m_beadTr, así que no se puede copiar
	GhostStrand(const GhostStrand&) = delete;
	GhostStrand& operator=(const GhostStrand&) = delete;

	// coloca las bolitas repartidas entre a y b, sin tocar los extremos
	void show(const Vector3D& a, const Vector3D& b) {
		for (int i = 0; i < BEADS; i++) {
			float t = float(i + 1) / float(BEADS + 1);
			m_beadTr[i].p = a + (b - a) * t;
		}
	}

	void hide() {
		for (int i = 0; i < BEADS; i++) {
			m_beadTr[i].p = physx::PxVec3(0.f, m_hiddenY, 0.f);
		}
	}

private:
	static const int BEADS = 7;   // pocas y separadas: parece una línea discontinua
	const float m_hiddenY = -1000.f;   // aquí no se ven

	physx::PxTransform m_beadTr[BEADS];
	RenderItem* m_beads[BEADS];
	const Vector4 m_color = Vector4(0.6f, 1.f, 0.6f, 1.f);   // verde claro, como la bola fantasma
};
