#pragma once
#include "Scenes/PhysicsScene.h"
#include "Scenes/Game/Strand.h"
#include "Scenes/Game/Walker.h"
#include "Scenes/Game/GhostStrand.h"
#include "Scenes/Game/Pipe.h"
#include "ForceGenerators/GravityForceGenerator.h"
#include "ForceGenerators/GroundForceGenerator.h"
#include "ForceGenerators/SpringForceGenerator.h"
#include "ForceGenerators/AnchoredSpringForceGenerator.h"
#include "ForceGenerators/WindForceGenerator.h"
#include "ForceGenerators/ExplosionForceGenerator.h"
#include "Audio/AudioPlayer.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <string>
#include <vector>

class GooScene : public PhysicsScene {
public:
	explicit GooScene(std::string name) : PhysicsScene(std::move(name)) {}

	// crea el nivel con fuerzas, cubo, tubería, suelo, bolas sueltas, música y cámara
	void init() override {
		m_gravity = new GravityForceGenerator(Vector3D(0.f, -9.8f, 0.f));
		// suelo blando
		m_ground = new GroundForceGenerator(0.f, m_ballRadius, 2000.f, 40.f, 2.f);
		// viento hacia abajo
		m_wind = new WindForceGenerator(Vector3D(0.f, -200.f, 0.f), Vector3D(0.f, 5.f, 0.f), 20.f, 1.f);
		m_wind->setActive(false);
		// explosión en el suelo a un lado del cubo
		m_explosion = new ExplosionForceGenerator(Vector3D(-6.f, m_ballRadius, 0.f), 30.f, 500.f, 0.3f);
		// la escena guarda las fuerzas para borrarlas al final; el sistema las aplica a sus bolas
		addForce(m_gravity);
		addForce(m_ground);
		addForce(m_wind);
		addForce(m_explosion);

		// la estructura: sin aceleración fija, la gravedad va como fuerza y sin límite de zona
		// si el sistema borrase una bola, sus hebras apuntarían a memoria borrada
		m_structure = new ParticleSystem(Vector3D(), Vector3D(), 1e9f);
		m_structure->addForceGenerator(m_gravity);
		m_structure->addForceGenerator(m_ground);
		m_structure->addForceGenerator(m_wind);
		m_structure->addForceGenerator(m_explosion);
		addSystem(m_structure);

		buildBox(0.f, 0.f, m_strandLength);   // el cubo en el centro, con la base pegada al suelo

		// tubería encima del cubo, con la boca a 3 cubos de altura por encima de su cara de arriba
		float boxTop = m_ballRadius + m_strandLength;
		m_pipe = new Pipe(Vector3D(0.f, boxTop + 3.f * m_strandLength, 0.f));

		// suelo para verlo
		m_floorTr = physx::PxTransform(physx::PxVec3(0.f, -0.1f, 0.f));
		m_floor = new RenderItem(CreateShape(physx::PxBoxGeometry(50.f, 0.1f, 50.f)), &m_floorTr, Vector4(0.45f, 0.35f, 0.25f, 1.f));

		// bolas sueltas andando por hebras al azar
		std::uniform_int_distribution<int> pickStrand(0, static_cast<int>(m_springs.size()) - 1);
		for (int i = 0; i < m_walkerCount; i++) {
			m_walkers.push_back(new Walker(m_springs[pickStrand(m_random)], m_walkerRadius, m_walkerSpeed, m_random));
		}

		// hebras fantasma ya creadas y escondidas, se reutilizan en cada frame
		for (int i = 0; i < m_maxGhostStrands; i++) {
			m_ghostStrands.push_back(new GhostStrand(m_ghostBeadRadius));
		}

		m_holding = false;
		m_ghostFixed = false;
		m_target = nullptr;
		SetCrosshairVisible(true);   // punto de mira en el centro: ahí apuntas para coger bolas
		playLevelMusic();

		// cámara delante del cubo, mirando recto: se ven el cubo abajo y la tubería arriba
		GetCamera()->setView(physx::PxVec3(0.f, 7.f, 17.f), physx::PxVec3(0.f, 0.f, -1.f));
		m_aimDistance = 6.f;
	}

	// un frame del juego
	void update(double dt) override {
		// 1. física de la estructura
		updateInSteps(dt, m_maxStep);

		// 2. bolas que andan
		// no son física, cada una avanza por su hebra
		for (Walker* w : m_walkers) {
			w->update(dt, m_springs, m_random);
		}

		// 3. lo que hace el jugador
		if (m_holding) updateGhost();
		else updateTarget();

		// 4. dibujo de las hebras
		for (Strand* s : m_strands) {
			s->update();
		}
	}

	// teclas del juego
	void keyPress(unsigned char key, const physx::PxTransform& camera) override {
		switch (key) {
		case 'h': case 'H':
			toggleForce(m_wind, "Viento");
			break;
		case 'e': case 'E':
			m_explosion->explode();
			break;
		case ' ':
			if (m_holding) placeBall();
			else grabTarget();
			break;
		case 'f': case 'F':
			toggleFixGhost();
			break;
		case 'q': case 'Q':
			dropBall();
			break;
		case '+':
			changeAimDistance(1.f);
			break;
		case '-':
			changeAimDistance(-1.f);
			break;
		case 'r': case 'R':
			// reiniciar: se borra todo y se vuelve a crear el nivel
			cleanup();
			init();
			break;
		}
	}

	// con la bola fijada, pinchar encima de ella y arrastrar la lleva pegada al ratón
	// pinchando fuera de la bola, el ratón gira la cámara como siempre
	bool mouseButton(int button, int state, int x, int y) override {
		if (button != GLUT_LEFT_BUTTON) return false;
		if (state == GLUT_UP) {
			bool wasDragging = m_draggingGhost;
			m_draggingGhost = false;
			return wasDragging;
		}
		if (!m_holding || !m_ghostFixed) return false;

		Vector3D eye = Vector3D(GetCamera()->getEye());
		Vector3D ray = Vector3D(GetMouseRay(x, y));
		if (!rayHitsGhost(eye, ray)) return false;

		// se arrastra por el plano que pasa por la bola y mira a la cámara: así no se acerca ni se aleja
		m_draggingGhost = true;
		m_dragNormal = Vector3D(GetCamera()->getDir());
		m_dragPlanePoint = m_ghostPos;
		// lo que hay entre el punto pinchado y el centro, para que la bola no dé un salto al cogerla
		m_dragOffset = m_ghostPos - rayOnDragPlane(eye, ray);
		return true;
	}

	// mientras se arrastra, la bola va a donde el rayo del ratón corta el plano de arrastre
	bool mouseMove(int x, int y) override {
		if (!m_draggingGhost) return false;
		Vector3D eye = Vector3D(GetCamera()->getEye());
		Vector3D target = rayOnDragPlane(eye, Vector3D(GetMouseRay(x, y))) + m_dragOffset;
		moveGhost(target - m_ghostPos);
		return true;
	}

	// borra todo lo que creó init; los dibujos que apuntan a bolas se borran antes que las bolas
	void cleanup() override {
		for (Strand* s : m_strands) delete s;   // solo el dibujo; los muelles los borra PhysicsScene
		m_strands.clear();
		for (Walker* w : m_walkers) delete w;
		m_walkers.clear();
		m_target = nullptr;
		for (GhostStrand* g : m_ghostStrands) delete g;
		m_ghostStrands.clear();
		PhysicsScene::cleanup();   // borra el sistema (con las bolas) y las fuerzas (con los muelles)
		m_nodes.clear();
		m_springs.clear();
		if (m_floor) {
			m_floor->release();
			m_floor = nullptr;
		}
		delete m_pipe;
		m_pipe = nullptr;
		releaseGhost();
		SetCrosshairVisible(false);   // las demás escenas no lo usan
		AudioPlayer::closeAll();
	}

private:
	// colores: lo colocado (bolas y hebras) es oscuro; las bolas que andan, más claras, destacan encima
	const Vector4 m_nodeColor = Vector4(0.08f, 0.08f, 0.08f, 1.f);
	const Vector4 m_strandColor = Vector4(0.22f, 0.22f, 0.24f, 1.f);

	const float m_ballRadius = 0.4f;      // bolas colocadas, más pequeñas que las que andan, al colocarlas encogen
	// alcance al colocar una bola, va antes que m_strandLength porque los miembros se inician en este orden
	// es lo que mide una arista del cubo: lo que se coloca sigue el mismo tamaño que la estructura
	const float m_maxReach = 3.5f;
	const float m_strandLength = m_maxReach;   // aristas del cubo inicial: igual que el alcance al colocar
	// con la misma dureza que con 2,5 m: al ser más largas se deforman algo menos en proporción
	const float m_strandK = 200.f;        // dureza de las hebras
	const float m_strandDamping = 16.f;   // amortiguación de las hebras
	const float m_beadRadius = 0.1f;      // bolitas del dibujo de las hebras
	const double m_maxStep = 1.0 / 120.0; // hebras más duras: pasos más pequeños para que no exploten

	int m_level = 1;   // por ahora solo hay un nivel, elige la música

	// bolas que andan
	const int m_walkerCount = 8;          // las que hay al empezar: son las únicas que se pueden colocar
	const float m_walkerRadius = 0.5f;    // un poco más grandes que las colocadas
	const float m_walkerSpeed = 1.f;      // m/s por la hebra
	const float m_grabDistance = 10.f;    // solo se coge una bola a menos de esto de la cámara
	const float m_grabRadius = 1.f;       // cuánto puede separarse la bola de la línea de la mirada

	// colocar bolas
	// una bola nueva se une a las m_maxLinks más cercanas que tenga a menos de m_maxReach
	const int m_maxLinks = 4;
	// el punto de mira está a esta distancia delante de la cámara
	float m_aimDistance = 6.f;
	const float m_minAimDistance = 2.f;
	const float m_maxAimDistance = 15.f;
	// bola fijada: se arrastra pinchándola con el ratón
	const float m_ghostDepthStep = 0.25f;
	const float m_ghostPickMargin = 1.5f;   // se puede pinchar hasta 1,5 veces su radio
	bool m_draggingGhost = false;
	Vector3D m_dragNormal;       // dirección de la cámara al pinchar: el plano de arrastre mira hacia ella
	Vector3D m_dragPlanePoint;   // centro de la bola al pinchar: el plano pasa por ahí
	Vector3D m_dragOffset;       // del punto pinchado al centro de la bola
	static const int m_maxGhostStrands = 4;   // una por cada unión que puede tener una bola nueva (m_maxLinks)
	const float m_ghostBeadRadius = 0.07f;

	ParticleSystem* m_structure{ nullptr };
	ForceGenerator* m_gravity{ nullptr };
	ForceGenerator* m_ground{ nullptr };
	ForceGenerator* m_wind{ nullptr };
	ExplosionForceGenerator* m_explosion{ nullptr };
	std::vector<Particle*> m_nodes;                 // bolas de la estructura
	std::vector<SpringForceGenerator*> m_springs;   // muelles de las hebras, por aquí andan las bolas
	std::vector<Strand*> m_strands;                 // dibujo de las hebras

	std::vector<Walker*> m_walkers;
	Walker* m_target{ nullptr };   // la que cogerías ahora con espacio, o nullptr
	std::mt19937 m_random{ std::random_device{}() };

	physx::PxTransform m_floorTr;
	RenderItem* m_floor{ nullptr };
	Pipe* m_pipe{ nullptr };   // meta del nivel; por ahora solo se dibuja

	// bola fantasma: solo existe mientras llevas una bola; verde si se puede soltar ahí, roja si no
	bool m_holding = false;
	bool m_ghostFixed = false;   // con F se queda quieta donde está aunque muevas la cámara
	Vector3D m_ghostPos;         // dónde se colocaría la bola si pulsas Espacio
	physx::PxTransform m_ghostTr;   // el dibujo de la fantasma lee su posición de aquí
	RenderItem* m_ghost{ nullptr };
	std::vector<GhostStrand*> m_ghostStrands;   // creadas en init y escondidas; se enseñan las que hagan falta
	const Vector4 m_canPlaceColor = Vector4(0.2f, 0.9f, 0.3f, 1.f);
	const Vector4 m_cannotPlaceColor = Vector4(0.9f, 0.2f, 0.2f, 1.f);

	// PIEZAS DE LA ESTRUCTURA

	// bola de la estructura: una partícula de 1 kg que mueven la gravedad, el suelo y sus hebras
	Particle* addNode(Vector3D pos) {
		ParticleProperties props;
		props.radius = m_ballRadius;
		props.color = m_nodeColor;
		props.lifeTime = 1e9;                              // no mueren
		props.damping = 0.9f;   // cada segundo conserva el 90 % de su velocidad: un poco de rozamiento con el aire
		Particle* p = new Particle(pos, Vector3D(), Vector3D(), props);
		m_structure->addParticle(p);
		m_nodes.push_back(p);
		return p;
	}

	// la hebra es una fuerza más: la escena la borra y el sistema la aplica
	// su longitud natural es la distancia a la que están las bolas al crearla: nace sin tensión
	void addStrand(Particle* a, Particle* b) {
		float length = (a->getPos() - b->getPos()).magnitude();
		SpringForceGenerator* spring = new SpringForceGenerator(a, b, m_strandK, length, m_strandDamping);
		addForce(spring);
		m_structure->addForceGenerator(spring);
		m_springs.push_back(spring);
		Strand* strand = new Strand(spring, m_beadRadius);
		strand->setNeutralColor(m_strandColor);
		m_strands.push_back(strand);
	}

	// COGER BOLAS

	// la bola que anda más cerca de la línea de la mirada, si está a menos de m_grabDistance de la cámara
	Walker* findTarget() const {
		Camera* cam = GetCamera();
		Vector3D eye = cam->getEye();
		Vector3D dir = cam->getDir();

		Walker* best = nullptr;
		float bestSide = m_grabRadius;
		for (Walker* w : m_walkers) {
			Vector3D toBall = w->getPos() - eye;
			float ahead = toBall.dot(dir);   // cuánto está por delante de la cámara
			if (ahead <= 0.f || ahead > m_grabDistance) continue;
			float side = (toBall - dir * ahead).magnitude();   // cuánto se separa de la línea de la mirada
			if (side < bestSide) {
				bestSide = side;
				best = w;
			}
		}
		return best;
	}

	// pinta de amarillo solo la bola que cogerías
	void updateTarget() {
		m_target = findTarget();
		for (Walker* w : m_walkers) {
			w->setTargeted(w == m_target);
		}
	}

	// quita la bola de las hebras y aparece la fantasma para colocarla
	void grabTarget() {
		if (m_target == nullptr) {
			return;
		}
		for (size_t i = 0; i < m_walkers.size(); i++) {
			if (m_walkers[i] == m_target) {
				m_walkers.erase(m_walkers.begin() + i);
				break;
			}
		}
		delete m_target;
		m_target = nullptr;

		m_holding = true;
		m_ghostFixed = false;
		m_ghostTr = physx::PxTransform(physx::PxVec3(0.f, 0.f, 0.f));
		// la que llevas mide como las que andan: al soltarla se nota que encoge
		m_ghost = new RenderItem(CreateShape(physx::PxSphereGeometry(m_walkerRadius)), &m_ghostTr, m_cannotPlaceColor);
		updateGhost();
		playGooSound();
		std::cout << "Bola cogida. Quedan " << m_walkers.size() << " andando\n";
	}

	// dónde iría la bola nueva, delante de la cámara, nunca por debajo del suelo
	Vector3D aimPoint() const {
		Camera* cam = GetCamera();
		Vector3D aim = Vector3D(cam->getEye()) + Vector3D(cam->getDir()) * m_aimDistance;
		if (aim.y < m_ballRadius) aim.y = m_ballRadius;
		return aim;
	}

	// las bolas a las que se uniría una bola nueva en pos
	std::vector<Particle*> nodesInReach(const Vector3D& pos) const {
		// primero todas las que están a su alcance, con su distancia
		std::vector<std::pair<float, Particle*>> inReach;
		for (Particle* p : m_nodes) {
			float distance = (p->getPos() - pos).magnitude();
			if (distance < m_maxReach) inReach.push_back(std::make_pair(distance, p));
		}

		// se ordenan de más cerca a más lejos (el pair se ordena por su primer valor, la distancia)
		std::sort(inReach.begin(), inReach.end(),
			[](const std::pair<float, Particle*>& a, const std::pair<float, Particle*>& b) { return a.first < b.first; });

		std::vector<Particle*> result;
		for (size_t i = 0; i < inReach.size() && static_cast<int>(i) < m_maxLinks; i++) {
			result.push_back(inReach[i].second);
		}
		return result;
	}

	// se puede si hay alguna bola a su alcance y ninguna pegada
	bool canPlace(const Vector3D& pos) const {
		for (Particle* p : m_nodes) {
			if ((p->getPos() - pos).magnitude() < 2.f * m_ballRadius) return false;
		}
		return !nodesInReach(pos).empty();
	}

	// suelta la bola donde está la fantasma y la une con una hebra a cada bola a su alcance
	void placeBall() {
		if (!canPlace(m_ghostPos)) {
			std::cout << "No se puede: no hay ninguna bola a menos de " << m_maxReach << " m o esta pegada a otra (Q la devuelve)\n";
			return;
		}
		// las vecinas se buscan antes de crearla, para que no se encuentre a sí misma
		std::vector<Particle*> neighbours = nodesInReach(m_ghostPos);
		Particle* ball = addNode(m_ghostPos);
		for (Particle* other : neighbours) {
			addStrand(ball, other);
		}

		m_holding = false;
		m_ghostFixed = false;
		releaseGhost();
		playGooSound();
		std::cout << "Bola colocada con " << neighbours.size() << " hebras. Quedan " << m_walkers.size() << " andando\n";
	}

	// cada nivel tiene su canción
	void playLevelMusic() {
		std::string file = "level" + std::to_string(m_level) + ".mp3";
		if (!AudioPlayer::playMusic(file)) AudioPlayer::playMusic("music.wav");   // si falta la canción, la de reserva
	}

	// coger, colocar o devolver una bola: suena uno de los 4 sonidos al azar
	void playGooSound() {
		std::uniform_int_distribution<int> pick(1, 4);
		AudioPlayer::playEffect("discovery" + std::to_string(pick(m_random)) + ".mp3");
	}

	void dropBall() {
		if (!m_holding) return;
		SpringForceGenerator* closest = nullptr;
		float bestDistance = 1e9f;
		for (SpringForceGenerator* s : m_springs) {
			Vector3D middle = (s->getA()->getPos() + s->getB()->getPos()) * 0.5f;
			float distance = (middle - m_ghostPos).magnitude();
			if (distance < bestDistance) {
				bestDistance = distance;
				closest = s;
			}
		}
		if (closest != nullptr) m_walkers.push_back(new Walker(closest, m_walkerRadius, m_walkerSpeed, m_random));

		m_holding = false;
		m_ghostFixed = false;
		releaseGhost();
		playGooSound();
		std::cout << "Bola devuelta a la estructura. Quedan " << m_walkers.size() << " andando\n";
	}

	void toggleFixGhost() {
		if (!m_holding) {
			std::cout << "Primero coge una bola\n";
			return;
		}
		m_ghostFixed = !m_ghostFixed;
		m_draggingGhost = false;
		if (m_ghostFixed) std::cout << "Bola fijada: pinchala con el raton y arrastrala; + / - la acerca o la aleja\n";
		else std::cout << "Bola suelta: vuelve a seguir a la camara\n";
	}

	void changeAimDistance(float delta) {
		if (m_holding && m_ghostFixed) {
			moveGhost(Vector3D(GetCamera()->getDir()) * (delta * m_ghostDepthStep));
			return;
		}
		m_aimDistance += delta;
		if (m_aimDistance < m_minAimDistance) m_aimDistance = m_minAimDistance;
		if (m_aimDistance > m_maxAimDistance) m_aimDistance = m_maxAimDistance;
		std::cout << "Punto de mira a " << m_aimDistance << " m\n";
	}

	// el rayo del ratón pasa por la bola fantasma (con algo de margen para que sea fácil pincharla)
	bool rayHitsGhost(const Vector3D& eye, const Vector3D& ray) const {
		Vector3D toGhost = m_ghostPos - eye;
		float ahead = toGhost.dot(ray);   // ray está normalizado
		if (ahead <= 0.f) return false;   // detrás de la cámara
		float side = (toGhost - ray * ahead).magnitude();
		return side < m_walkerRadius * m_ghostPickMargin;
	}

	// dónde corta el rayo del ratón al plano de arrastre
	Vector3D rayOnDragPlane(const Vector3D& eye, const Vector3D& ray) const {
		float facing = ray.dot(m_dragNormal);
		if (facing < 0.05f) return m_ghostPos - m_dragOffset;   // casi paralelo al plano: no se mueve
		float t = (m_dragPlanePoint - eye).dot(m_dragNormal) / facing;
		return eye + ray * t;
	}

	// mueve la bola fijada, sin dejar que baje del suelo
	void moveGhost(const Vector3D& offset) {
		m_ghostPos = m_ghostPos + offset;
		if (m_ghostPos.y < m_ballRadius) m_ghostPos.y = m_ballRadius;
	}

	// mueve la fantasma, le pone el color y dibuja las uniones que tendría
	void updateGhost() {
		if (!m_ghostFixed) m_ghostPos = aimPoint();
		m_ghostTr.p = m_ghostPos;
		if (canPlace(m_ghostPos)) m_ghost->color = m_canPlaceColor;
		else m_ghost->color = m_cannotPlaceColor;

		std::vector<Particle*> neighbours = nodesInReach(m_ghostPos);
		for (int i = 0; i < m_maxGhostStrands; i++) {
			if (i < static_cast<int>(neighbours.size())) m_ghostStrands[i]->show(m_ghostPos, neighbours[i]->getPos());
			else m_ghostStrands[i]->hide();
		}
	}

	// quita la fantasma y sus uniones
	void releaseGhost() {
		if (m_ghost != nullptr) {
			m_ghost->release();
			m_ghost = nullptr;
		}
		m_draggingGhost = false;
		for (GhostStrand* g : m_ghostStrands) g->hide();
	}

	// ESTRUCTURAS INICIALES

	// pega una bola al suelo donde está ahora, con un muelle muy duro
	void anchor(Particle* p) {
		AnchoredSpringForceGenerator* a = new AnchoredSpringForceGenerator(p, p->getPos(), 1000.f, 30.f);
		addForce(a);
		m_structure->addForceGenerator(a);
	}

	// caja de 8 bolas con las 4 de abajo pegadas al suelo, centrada
	void buildBox(float x, float z, float side) {
		float h = side / 2.f;
		float bottomY = m_ballRadius;
		float topY = m_ballRadius + side;

		// esquinas de abajo y de arriba en el mismo orden, dando la vuelta a la caja
		Particle* bottom[4] = {
			addNode(Vector3D(x - h, bottomY, z - h)),
			addNode(Vector3D(x + h, bottomY, z - h)),
			addNode(Vector3D(x + h, bottomY, z + h)),
			addNode(Vector3D(x - h, bottomY, z + h))
		};
		Particle* top[4] = {
			addNode(Vector3D(x - h, topY, z - h)),
			addNode(Vector3D(x + h, topY, z - h)),
			addNode(Vector3D(x + h, topY, z + h)),
			addNode(Vector3D(x - h, topY, z + h))
		};
		for (int i = 0; i < 4; i++) {
			anchor(bottom[i]);
		}

		// cada vuelta hace una cara lateral: la esquina i y la siguiente
		for (int i = 0; i < 4; i++) {
			int next = (i + 1) % 4;
			addStrand(bottom[i], bottom[next]);   // arista de abajo
			addStrand(top[i], top[next]);         // arista de arriba
			addStrand(bottom[i], top[i]);         // arista vertical
			addStrand(bottom[i], top[next]);      // las dos diagonales de la cara lateral
			addStrand(bottom[next], top[i]);
		}

		// diagonales de la cara de abajo y de la de arriba
		addStrand(bottom[0], bottom[2]);
		addStrand(bottom[1], bottom[3]);
		addStrand(top[0], top[2]);
		addStrand(top[1], top[3]);
	}
};
