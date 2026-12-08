#pragma once
#include "Scenes/PhysicsScene.h"
#include "Scenes/Game/Strand.h"
#include "ForceGenerators/GravityForceGenerator.h"
#include "ForceGenerators/GroundForceGenerator.h"
#include "ForceGenerators/WindForceGenerator.h"
#include "ForceGenerators/SpringForceGenerator.h"
#include "ForceGenerators/AnchoredSpringForceGenerator.h"
#include "ForceGenerators/RubberBandForceGenerator.h"
#include "ForceGenerators/TimedForceGenerator.h"
#include <cmath>
#include <iostream>
#include <vector>

// práctica 4: muelles
// izquierda: bola colgada de un cubo (actividad 1)
// centro: dos bolas con un muelle y dos con una goma, sin gravedad (actividad 2)
// derecha: slinky (opcional)
// + / - dureza de todos los muelles, I integrador, B amortiguación de la bola colgada,
// F empujón a la bola colgada, G gravedad del centro, H viento del centro, R reiniciar
class SpringsScene : public PhysicsScene {
public:
	explicit SpringsScene(std::string name) : PhysicsScene(std::move(name)) {}

	void init() override {
		// al entrar en la escena, todo como al principio
		m_k = 20.f;
		m_integrator = Integrator::EULER_SEMI;
		m_dampingMode = 0;
		build();
		std::cout << "+ / - dureza, I integrador, B amortiguacion, F empujon, G gravedad, H viento, R reiniciar\n";
	}

	void update(double dt) override {
		updateInSteps(dt, m_maxStep);

		// si una bola se va muy lejos (con Euler explícito los muelles acaban explotando), se vuelve a empezar
		for (Particle* p : m_particles) {
			float d = p->getPos().magnitude();
			if (d > 200.f || std::isnan(d)) {
				std::cout << "Una bola se ha ido demasiado lejos: se reinicia\n";
				rebuild();
				return;
			}
		}

		// las hebras se dibujan donde han quedado las bolas
		for (Strand* s : m_strands) {
			s->update();
		}
	}

	void keyPress(unsigned char key, const physx::PxTransform& camera) override {
		switch (key) {
		case '+':
			if (m_k * 2.f <= m_maxK) changeK(m_k * 2.f);
			break;
		case '-':
			if (m_k / 2.f >= m_minK) changeK(m_k / 2.f);
			break;
		case 'i': case 'I':
			switchIntegrator();
			break;
		case 'b': case 'B':
			m_dampingMode = (m_dampingMode + 1) % 4;
			m_mainSpring->setDamping(mainDamping());
			printDamping();
			break;
		case 'f': case 'F':
			m_push->start();
			break;
		case 'g': case 'G':
			toggleForce(m_pairsGravity, "Gravedad (centro)");
			break;
		case 'h': case 'H':
			toggleForce(m_wind, "Viento (centro)");
			break;
		case 'r': case 'R':
			rebuild();
			break;
		}
	}

	void cleanup() override {
		for (Strand* s : m_strands) delete s;   // solo el dibujo; los muelles los borra PhysicsScene
		m_strands.clear();
		for (RenderItem* r : m_boxes) r->release();
		m_boxes.clear();
		PhysicsScene::cleanup();   // borra los sistemas (con las bolas) y las fuerzas (con los muelles)
		m_particles.clear();
		m_springs.clear();
		m_anchoredSprings.clear();
	}

private:
	const double m_maxStep = 1.0 / 120.0;   // pasos pequeños e iguales siempre, vaya a los fps que vaya
	const float m_minK = 5.f;
	const float m_maxK = 3000.f;            // con más, la amortiguación fuerte deja de ser estable

	// lo que se cambia con el teclado (R lo mantiene, volver a entrar en la escena no)
	float m_k = 20.f;
	Integrator m_integrator = Integrator::EULER_SEMI;
	int m_dampingMode = 0;   // 0 sin amortiguar, 1 subamortiguado, 2 crítico, 3 sobreamortiguado

	ForceGenerator* m_pairsGravity{ nullptr };
	ForceGenerator* m_wind{ nullptr };
	TimedForceGenerator* m_push{ nullptr };
	AnchoredSpringForceGenerator* m_mainSpring{ nullptr };   // el de la actividad 1
	Particle* m_mainBall{ nullptr };

	std::vector<Particle*> m_particles;   // todas (las borran sus sistemas, aquí solo se apuntan)
	std::vector<SpringForceGenerator*> m_springs;   // los borra PhysicsScene, aquí para cambiarles la k
	std::vector<AnchoredSpringForceGenerator*> m_anchoredSprings;
	std::vector<Strand*> m_strands;       // dibujo de los muelles

	// suelo y los dos cubos de anclaje, solo para verlos
	physx::PxTransform m_boxTr[3];
	std::vector<RenderItem*> m_boxes;

	void rebuild() {
		cleanup();
		build();
	}

	void build() {
		ForceGenerator* gravity = new GravityForceGenerator(Vector3D(0.f, -9.8f, 0.f));
		ForceGenerator* ground = new GroundForceGenerator(0.f, 0.65f, 2000.f, 40.f, 2.f);
		// la gravedad del centro va aparte para poder quitarla sin que se caiga lo demás
		m_pairsGravity = new GravityForceGenerator(Vector3D(0.f, -9.8f, 0.f));
		m_pairsGravity->setActive(false);
		// viento flojo hacia el fondo en la zona del centro
		m_wind = new WindForceGenerator(Vector3D(0.f, 0.f, -5.f), Vector3D(0.f, 10.f, 0.f), 15.f, 0.5f);
		m_wind->setActive(false);
		// empujón hacia abajo durante 0.3 s
		m_push = new TimedForceGenerator(Vector3D(0.f, -40.f, 0.f), 0.3);
		addForce(gravity);
		addForce(ground);
		addForce(m_pairsGravity);
		addForce(m_wind);
		addForce(m_push);

		// un sistema por actividad, sin aceleración fija (la gravedad va como fuerza) y sin límite de zona:
		// si un sistema borrase una bola, sus muelles apuntarían a memoria borrada
		ParticleSystem* main = new ParticleSystem(Vector3D(), Vector3D(), 1e9f);
		main->addForceGenerator(gravity);
		main->addForceGenerator(ground);
		main->addForceGenerator(m_push);
		addSystem(main);

		ParticleSystem* pairs = new ParticleSystem(Vector3D(), Vector3D(), 1e9f);
		pairs->addForceGenerator(m_pairsGravity);
		pairs->addForceGenerator(ground);
		pairs->addForceGenerator(m_wind);
		addSystem(pairs);

		ParticleSystem* slinky = new ParticleSystem(Vector3D(), Vector3D(), 1e9f);
		slinky->addForceGenerator(gravity);
		slinky->addForceGenerator(ground);
		addSystem(slinky);

		buildMain(main);
		buildPairs(pairs);
		buildSlinky(slinky);

		// suelo para verlo
		addBox(0, Vector3D(0.f, -0.1f, 0.f), Vector3D(40.f, 0.1f, 20.f), Vector4(0.45f, 0.35f, 0.25f, 1.f));
	}

	// actividad 1: bola colgada de un cubo con un muelle de longitud natural 6
	void buildMain(ParticleSystem* system) {
		Vector3D anchor(-18.f, 20.f, 0.f);
		addBox(1, anchor, Vector3D(0.5f, 0.5f, 0.5f), Vector4(0.6f, 0.6f, 0.6f, 1.f));

		// empieza 2 más abajo de su longitud natural para que ya oscile
		m_mainBall = addBall(system, anchor - Vector3D(0.f, 8.f, 0.f), 1.f, 0.6f, Vector4(1.f, 0.6f, 0.f, 1.f), 1.f);
		m_mainSpring = addAnchoredSpring(system, m_mainBall, anchor, 6.f);
		m_mainSpring->setDamping(mainDamping());
	}

	// actividad 2: un muelle y una goma, cada uno con dos bolas de masas 1 y 4
	// están separadas 9 con longitud natural 5: empiezan estirados
	void buildPairs(ParticleSystem* system) {
		// rozamiento con el aire (damping 0.7) para que, sin gravedad, el viento no se las lleve para siempre
		Particle* a = addBall(system, Vector3D(-4.5f, 14.f, 0.f), 1.f, 0.5f, Vector4(0.2f, 0.8f, 0.2f, 1.f), 0.7f);
		Particle* b = addBall(system, Vector3D(4.5f, 14.f, 0.f), 4.f, 0.8f, Vector4(0.1f, 0.5f, 0.1f, 1.f), 0.7f);
		addSpring(system, new SpringForceGenerator(a, b, m_k, 5.f, 0.2f));

		Particle* c = addBall(system, Vector3D(-4.5f, 6.f, 0.f), 1.f, 0.5f, Vector4(0.9f, 0.2f, 0.6f, 1.f), 0.7f);
		Particle* d = addBall(system, Vector3D(4.5f, 6.f, 0.f), 4.f, 0.8f, Vector4(0.6f, 0.1f, 0.4f, 1.f), 0.7f);
		addSpring(system, new RubberBandForceGenerator(c, d, m_k, 5.f, 0.2f));
	}

	// opcional: slinky de 6 bolas en vertical, la primera colgada de un cubo
	// longitud natural 2.5 pero empiezan a 1.5: arrancan comprimidos y se estiran
	void buildSlinky(ParticleSystem* system) {
		Vector3D anchor(18.f, 24.f, 0.f);
		addBox(2, anchor, Vector3D(0.5f, 0.5f, 0.5f), Vector4(0.6f, 0.6f, 0.6f, 1.f));

		Particle* previous = nullptr;
		for (int i = 0; i < 6; i++) {
			Vector3D pos = anchor - Vector3D(0.f, 1.5f * (i + 1), 0.f);
			Particle* p = addBall(system, pos, 0.5f, 0.4f, Vector4(0.3f, 0.6f, 1.f, 1.f), 1.f);
			if (previous == nullptr) {
				addAnchoredSpring(system, p, anchor, 2.5f)->setDamping(0.2f);   // la primera, al cubo
			}
			else {
				addSpring(system, new SpringForceGenerator(previous, p, m_k, 2.5f, 0.2f));   // cada una a la anterior
			}
			previous = p;
		}
	}

	Particle* addBall(ParticleSystem* system, Vector3D pos, float mass, float radius, Vector4 color, float damping) {
		ParticleProperties props;
		props.mass = mass;
		props.radius = radius;
		props.color = color;
		props.lifeTime = 1e9;   // no mueren
		props.damping = damping;
		props.integrator = m_integrator;
		Particle* p = new Particle(pos, Vector3D(), Vector3D(), props);
		system->addParticle(p);
		m_particles.push_back(p);
		return p;
	}

	// el muelle es una fuerza más: la escena la borra y el sistema la aplica
	void addSpring(ParticleSystem* system, SpringForceGenerator* spring) {
		addForce(spring);
		system->addForceGenerator(spring);
		m_springs.push_back(spring);
		m_strands.push_back(new Strand(spring));
	}

	AnchoredSpringForceGenerator* addAnchoredSpring(ParticleSystem* system, Particle* p, Vector3D anchor, float restLength) {
		AnchoredSpringForceGenerator* spring = new AnchoredSpringForceGenerator(p, anchor, m_k, 0.f, restLength);
		addForce(spring);
		system->addForceGenerator(spring);
		m_anchoredSprings.push_back(spring);
		m_strands.push_back(new Strand(anchor, p, restLength));
		return spring;
	}

	void addBox(int index, Vector3D pos, Vector3D halfSize, Vector4 color) {
		m_boxTr[index] = physx::PxTransform(pos);
		physx::PxShape* shape = CreateShape(physx::PxBoxGeometry(halfSize.x, halfSize.y, halfSize.z));
		m_boxes.push_back(new RenderItem(shape, &m_boxTr[index], color));
	}

	// cambia la dureza de todos los muelles
	void changeK(float k) {
		m_k = k;
		for (SpringForceGenerator* s : m_springs) s->setK(k);
		for (AnchoredSpringForceGenerator* s : m_anchoredSprings) s->setK(k);
		m_mainSpring->setDamping(mainDamping());   // la crítica depende de k
		std::cout << "k = " << m_k << "\n";
	}

	void switchIntegrator() {
		if (m_integrator == Integrator::EULER_SEMI) {
			m_integrator = Integrator::EULER;
			std::cout << "Integrador: Euler explicito\n";
		}
		else {
			m_integrator = Integrator::EULER_SEMI;
			std::cout << "Integrador: Euler semi-implicito\n";
		}
		for (Particle* p : m_particles) p->setIntegrator(m_integrator);
	}

	// amortiguación de la bola colgada según el modo, a partir de la crítica: bc = 2 * raiz(k * m)
	float mainDamping() const {
		float bc = 2.f * std::sqrt(m_k * m_mainBall->getMass());
		if (m_dampingMode == 1) return 0.25f * bc;
		if (m_dampingMode == 2) return bc;
		if (m_dampingMode == 3) return 2.f * bc;
		return 0.f;
	}

	void printDamping() const {
		const char* names[4] = { "sin amortiguar", "subamortiguado", "amortiguado critico", "sobreamortiguado" };
		std::cout << "Bola colgada: " << names[m_dampingMode] << " (b = " << mainDamping() << ")\n";
	}
};