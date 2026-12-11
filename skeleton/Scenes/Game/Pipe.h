#pragma once
#include "RenderUtils.hpp"
#include "Math/Vector3D.h"

// la meta del nivel 
// por ahora solo se dibuja
class Pipe
{
public:
	// centro de la boca, por donde se abre hacia abajo, el tubo sube desde ahí
	Pipe(const Vector3D& mouth) : m_mouth(mouth) {
		physx::PxVec3 m = mouth;
		m_bodyTr = physx::PxTransform(m + physx::PxVec3(0.f, m_lipHalfHeight + m_bodyHalfHeight, 0.f));
		m_lipTr = physx::PxTransform(m);
		m_holeTr = physx::PxTransform(m - physx::PxVec3(0.f, m_lipHalfHeight, 0.f));

		m_body = new RenderItem(CreateShape(physx::PxBoxGeometry(m_bodyHalfWidth, m_bodyHalfHeight, m_bodyHalfWidth)), &m_bodyTr, m_bodyColor);
		m_lip = new RenderItem(CreateShape(physx::PxBoxGeometry(m_lipHalfWidth, m_lipHalfHeight, m_lipHalfWidth)), &m_lipTr, m_lipColor);
		// hueco negro justo debajo del borde: así se ve que la tubería está abierta
		m_hole = new RenderItem(CreateShape(physx::PxBoxGeometry(m_bodyHalfWidth, 0.02f, m_bodyHalfWidth)), &m_holeTr, m_holeColor);
	}

	~Pipe() {
		m_body->release();
		m_lip->release();
		m_hole->release();
	}

	// los render items apuntan a los transforms de dentro
	Pipe(const Pipe&) = delete;
	Pipe& operator=(const Pipe&) = delete;

	Vector3D getMouth() const { return m_mouth; }

private:
	Vector3D m_mouth;
	const float m_bodyHalfWidth = 0.8f;
	const float m_bodyHalfHeight = 6.f;   // 12 m de tubo hacia arriba
	const float m_lipHalfWidth = 1.1f;    // el borde de la boca, más ancho que el tubo
	const float m_lipHalfHeight = 0.35f;
	const Vector4 m_bodyColor = Vector4(0.42f, 0.45f, 0.48f, 1.f);
	const Vector4 m_lipColor = Vector4(0.3f, 0.32f, 0.35f, 1.f);
	const Vector4 m_holeColor = Vector4(0.02f, 0.02f, 0.02f, 1.f);

	physx::PxTransform m_bodyTr, m_lipTr, m_holeTr;
	RenderItem* m_body;
	RenderItem* m_lip;
	RenderItem* m_hole;
};
