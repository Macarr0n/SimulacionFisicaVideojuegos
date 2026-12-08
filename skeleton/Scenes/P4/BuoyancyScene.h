#pragma once
#include "Scenes/PhysicsScene.h"
#include "ForceGenerators/GravityForceGenerator.h"
#include "ForceGenerators/BuoyancyForceGenerator.h"
#include <cmath>
#include <iostream>

// práctica 4: flotación de un cubo en un líquido
// + / - masa, X / Z volumen, L cambiar de líquido, R reiniciar
class BuoyancyScene : public PhysicsScene {
public:
	explicit BuoyancyScene(std::string name) : PhysicsScene(std::move(name)) {}

	void init() override {
		// al entrar en la escena, todo como al principio
		m_mass = 4000.f;
		m_volume = 8.f;
		m_liquid = 0;
		build();
		std::cout << "+ / - masa, X / Z volumen, L liquido, R reiniciar\n";
		printState();
	}

	void update(double dt) override {
		updateInSteps(dt, 1.0 / 60.0);

		// el fondo: si el cubo llega, se queda apoyado
		Vector3D pos = m_cube->getPos();
		float lowest = m_bottom + std::cbrt(m_volume) * 0.5f;
		if (pos.y < lowest) {
			m_cube->setPos(Vector3D(pos.x, lowest, pos.z));
			m_cube->setVel(Vector3D());
		}
	}

	void keyPress(unsigned char key, const physx::PxTransform& camera) override {
		switch (key) {
		case '+':
			m_mass += 500.f;
			m_cube->setMass(m_mass);
			printState();
			break;
		case '-':
			if (m_mass > 500.f) m_mass -= 500.f;
			m_cube->setMass(m_mass);
			printState();
			break;
		case 'x': case 'X':
			if (m_volume < 27.f) m_volume += 1.f;
			resize();
			printState();
			break;
		case 'z': case 'Z':
			if (m_volume > 1.f) m_volume -= 1.f;
			resize();
			printState();
			break;
		case 'l': case 'L':
			m_liquid = (m_liquid + 1) % 4;
			m_buoyancy->setLiquid(m_liquids[m_liquid].density, m_liquids[m_liquid].drag);
			printState();
			break;
		case 'r': case 'R':
			cleanup();
			build();
			printState();
			break;
		}
	}

	void cleanup() override {
		releaseRender(m_cubeRender);
		releaseRender(m_waterRender);
		releaseRender(m_bottomRender);
		PhysicsScene::cleanup();   // borra el sistema (con el cubo) y las fuerzas
	}

private:
	// líquidos de la tarea opcional: más viscoso = más rozamiento (k1)
	struct Liquid {
		const char* name;
		float density;   // kg/m3
		float drag;      // k1 del rozamiento
	};
	const Liquid m_liquids[4] = {
		{ "agua", 1000.f, 8000.f },
		{ "aceite", 920.f, 15000.f },
		{ "miel", 1400.f, 25000.f },
		{ "mercurio", 13600.f, 12000.f }
	};

	const float m_surface = 12.f;  // altura del agua
	const float m_bottom = 0.f;    // fondo

	// lo que se cambia con el teclado (R lo mantiene, volver a entrar en la escena no)
	float m_mass = 4000.f;   // kg
	float m_volume = 8.f;    // m3
	int m_liquid = 0;

	Particle* m_cube{ nullptr };
	BuoyancyForceGenerator* m_buoyancy{ nullptr };

	physx::PxTransform m_waterTr, m_bottomTr;
	RenderItem* m_cubeRender{ nullptr };
	RenderItem* m_waterRender{ nullptr };
	RenderItem* m_bottomRender{ nullptr };

	void build() {
		float side = std::cbrt(m_volume);

		ForceGenerator* gravity = new GravityForceGenerator(Vector3D(0.f, -9.8f, 0.f));
		m_buoyancy = new BuoyancyForceGenerator(m_surface, side, m_volume, m_liquids[m_liquid].density, m_liquids[m_liquid].drag);
		addForce(gravity);
		addForce(m_buoyancy);

		ParticleSystem* system = new ParticleSystem(Vector3D(), Vector3D(), 1e9f);
		system->addForceGenerator(gravity);
		system->addForceGenerator(m_buoyancy);
		addSystem(system);

		// el cubo es una partícula invisible; lo que se ve es una caja que lee su posición
		ParticleProperties props;
		props.mass = m_mass;
		props.lifeTime = 1e9;   // no muere
		props.damping = 1.f;    // ya lo frena el líquido
		m_cube = new Particle(Vector3D(0.f, 16.f, 0.f), Vector3D(), Vector3D(), props, false);
		system->addParticle(m_cube);
		createCubeRender(side);

		// superficie del agua: una caja muy fina
		// solo por detrás del cubo, como un corte: el render no pinta transparencias y, si no, taparía la parte hundida
		m_waterTr = physx::PxTransform(physx::PxVec3(-10.f, m_surface, -10.f));
		m_waterRender = new RenderItem(CreateShape(physx::PxBoxGeometry(10.f, 0.02f, 10.f)), &m_waterTr, Vector4(0.2f, 0.5f, 1.f, 1.f));

		m_bottomTr = physx::PxTransform(physx::PxVec3(0.f, m_bottom - 0.1f, 0.f));
		m_bottomRender = new RenderItem(CreateShape(physx::PxBoxGeometry(15.f, 0.1f, 15.f)), &m_bottomTr, Vector4(0.45f, 0.35f, 0.25f, 1.f));
	}

	// cambia el tamaño del cubo: el empuje y el dibujo
	void resize() {
		float side = std::cbrt(m_volume);
		m_buoyancy->setSize(side, m_volume);
		releaseRender(m_cubeRender);
		createCubeRender(side);
	}

	void createCubeRender(float side) {
		float half = side * 0.5f;
		m_cubeRender = new RenderItem(CreateShape(physx::PxBoxGeometry(half, half, half)), m_cube->getPose(), Vector4(0.8f, 0.5f, 0.2f, 1.f));
	}

	// la quita y deja el puntero a nullptr, para no liberarla dos veces
	void releaseRender(RenderItem*& item) {
		if (item != nullptr) {
			item->release();
			item = nullptr;
		}
	}

	// compara el peso con el empuje si estuviera entero dentro
	void printState() {
		const Liquid& liquid = m_liquids[m_liquid];
		float density = m_mass / m_volume;
		std::cout << "Masa " << m_mass << " kg, volumen " << m_volume << " m3, densidad " << density
			<< " kg/m3 en " << liquid.name << " (" << liquid.density << "): ";
		if (density < liquid.density) std::cout << "flota\n";
		else if (density > liquid.density) std::cout << "se hunde\n";
		else std::cout << "caso limite: peso = empuje, se queda donde este bajo el agua\n";
	}
};