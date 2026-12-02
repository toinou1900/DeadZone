# DeadZone Engine

Squelette : SDL3 (fenetre/entrees) + bgfx (rendu). Cible : Windows et Linux.
Contenu actuel : rendu 3D, camera libre, chargement de modeles (Assimp : FBX, OBJ, STL, glTF/GLB, PLY, DAE, 3DS) avec
textures, ECS (EnTT) et physique (Jolt), joueur, tir, audio 3D (miniaudio) et ennemis (IA : vue, ouie, memoire). Shaders dans `shaders/`, compiles au build.

## Prerequis
- CMake >= 3.24, Git
- **Windows** : Visual Studio 2022 (charge de travail "Developpement Desktop C++")
- **Linux** (Debian/Ubuntu) :
  `sudo apt install build-essential cmake ninja-build git pkg-config libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev libxss-dev libgl1-mesa-dev libwayland-dev libxkbcommon-dev libasound2-dev libpulse-dev libudev-dev`
  (Arch/CachyOS : `sudo pacman -S base-devel cmake ninja git libx11 libxext libxrandr libxcursor libxi libxfixes libxss mesa wayland libxkbcommon alsa-lib libpulse`)

## Compiler
Windows :
    cmake --preset windows
    cmake --build --preset windows-release
    build\windows\Release\DeadZone.exe

Linux :
    cmake --preset linux
    cmake --build --preset linux
    ./build/linux/DeadZone

La premiere configuration telecharge SDL3 et bgfx (plusieurs minutes, c'est normal).

## Controles
Mode **joueur** (par defaut) :
- ZQSD (AZERTY) / WASD (QWERTY) : marcher (memes touches physiques), **Shift** : courir, **Espace** : sauter
- Souris : regarder, avec clic droit maintenu ou **Tab** pour verrouiller la souris (Tab de nouveau pour la liberer)
- **F** : passer en camera libre (on vole : Espace / Ctrl monter / descendre, Shift : vite). Le personnage devient
  visible (boite orange) ; en repassant en mode joueur, il vient se poser sous la camera.

Dans les deux modes :
- **Clic gauche** (maintenu : rafale) : tirer
- **B** : lancer une boite devant la camera
- **P** : mettre la physique en pause / la relancer
- **R** : reinitialiser la scene (sol, cube, joueur)
- Glisser un modele sur la fenetre : l'ajouter a la scene (il tombe sur le sol)
- Suppr / Retour arriere : retirer le dernier objet ajoute (modele ou boite)
- V : activer / couper la synchronisation verticale (vsync)
- **M** : couper / remettre le son
- **E** : faire apparaitre un ennemi du type selectionne (8 m devant toi, orientation au hasard)
- **T** : changer de type d'ennemi
- **F5** : recharger `assets/enemies.ini` (les ennemis deja presents prennent les nouvelles valeurs)
- Echap : quitter

## Notes
- Windows : le rendu utilise Direct3D 11 pour l'instant (D3D12 demande des shaders DXIL, a ajouter plus tard).
- Les shaders sont compiles par `shaderc` (construit avec bgfx) et integres au binaire.

## Charger un modele 3D
- Glisser-deposer un fichier sur la fenetre, ou : `DeadZone.exe chemin\vers\modele.fbx`
- Modeles de test fournis : `assets/torus.obj` (gris uni) et `assets/test_cube.obj` (cube texture)
- Le modele est recentre et mis a l'echelle automatiquement.
- STL / certains exports sont "Z vers le haut" : le modele peut apparaitre couche (pas encore corrige).

## Textures
- Textures de couleur (diffuse / base color) : PNG, JPG, TGA, BMP, GIF, PSD, HDR (via stb_image). DDS / KTX : non geres.
- Textures **integrees** au modele (FBX, GLB...) : lues directement dans le fichier.
- Textures **externes** : cherchees a cote du modele (chemin relatif), puis par nom de fichier dans le dossier du modele
  (les FBX contiennent souvent des chemins absolus propres a la machine de l'auteur).
- Mipmaps generees automatiquement. Un probleme (texture introuvable ou illisible) s'affiche en jaune a l'ecran.
- `assets/test_cube.png` sert a verifier l'orientation : sur la face avant, le rouge doit etre en haut a gauche,
  le vert en haut a droite, le bleu en bas a gauche, le jaune en bas a droite, et le "F" doit se lire normalement.
- Pas encore gere : normal maps, metal / rugosite, transparence, couleur de base glTF (le facteur est ignore
  quand une texture est presente).

## Physique (Jolt)
- Corps rigides en **boite** : gravite, collisions, frottement, rebond. Les modeles 3D utilisent leur **boite englobante**
  comme forme de collision (pas leur forme exacte).
- Simulation a **pas fixe de 1/60 s** : le resultat ne depend pas du nombre d'images par seconde.
- Le sol est un corps fixe (dessus a y = -2). Gravite : 9,81 m/s2 vers -Y. Une unite = un metre.
- Le composant `RigidBody` decrit le corps ; le corps est cree dans Jolt au premier tour de boucle, puis le moteur
  physique pilote le `Transform` de l'entite. Detruire l'entite detruit son corps.
- Capacite : jusqu'a **10 240 corps** simultanes. Au-dela, B et le glisser-deposer sont refuses avec un message
  (Suppr ou R pour en retirer).
- **Joueur** : capsule de 1,8 m (rayon 0,4 m), vitesses 5 m/s (marche) / 9 m/s (course), saut ~1,3 m, controle reduit en
  l'air. Personnage *cinematique* (Jolt `CharacterVirtual`) : les objets ne le repoussent pas, il glisse le long des murs,
  monte les marches (jusqu'a 40 cm) et colle au sol dans les descentes. Il pousse les petits objets avec une force
  limitee (3000 N, reglable dans `CharacterDesc::maxPushForce`) : un caisson bouge, un gros bloc l'arrete net.
  Un objet lance sur lui le heurte (et peut le repousser). S'il tombe du monde (y < -40), il reapparait au depart.
- **Interpolation** : la physique avance par pas de 1/60 s, mais l'affichage est interpole entre les deux derniers pas.
  Sans cela, a 200 FPS le mouvement (et surtout la camera) avancerait par a-coups.
- Pas encore : sphere / forme exacte, pentes raides, articulations, evenements de collision.

## Tir
- Clic gauche : un rayon (Jolt) part des yeux du joueur, portee 200 m, cadence 8 coups/s en maintenant le bouton.
- L'objet touche recoit une **impulsion** (800 N.s : un caisson part a ~4 m/s, un gros bloc ne bouge presque pas), perd
  **1 point de vie** (boites lancees : 3, cube : 5, modeles : 10) et est detruit a zero. Le sol n'a pas de points de vie.
- Une petite marque jaune apparait au point d'impact (composant `Lifetime`, detruite apres 0,35 s). Le viseur au centre
  de l'ecran devient rouge un court instant quand un tir touche.
- Le joueur ne se tire pas dessus : ses propres corps sont ignores par le rayon.

## Audio (miniaudio)
- Sons **3D positionnes** : stereo selon la direction (gauche / droite par rapport a ce que regarde le joueur), volume
  qui baisse avec la distance (1 m = plein volume, 20 m = environ 1/20). Les oreilles suivent la camera.
- Sons actuels : tir, impact (choc entre objets, balle qui touche), casse (objet detruit), pas, atterrissage.
  Le volume d'un impact depend de sa vitesse ; un gros tas d'objets ne joue que les 6 chocs les plus forts par image.
- Les sons sont **generes par le code** au demarrage (aucun fichier a distribuer). Pour utiliser de vrais sons, deposer
  des fichiers WAV dans `assets/sounds/` (a cote de l'executable, depuis le dossier de lancement) :
  `shot.wav`, `impact.wav`, `break.wav`, `step.wav`, `land.wav` — chacun remplace le son genere correspondant.
- Pas de peripherique audio (ou pilote absent) : le message `Audio : aucun peripherique...` s'affiche et le jeu
  continue sans son. Linux : miniaudio charge ALSA / PulseAudio / PipeWire a l'execution, rien de plus a installer.
- Repere : le moteur est en main gauche (+Z devant), miniaudio en main droite ; `audio.cpp` inverse Z, sinon la gauche
  et la droite seraient inversees.

## Ennemis (IA)
Un ennemi est une entite avec les composants `Enemy`, `Team`, `Perception`, `Locomotion`, `Brain`, `CharacterBody`
(`ai.cpp` fait tourner le tout). Tout est regle par des donnees pures dans **`assets/enemies.ini`** : modifie le fichier
pendant que le jeu tourne, appuie sur **F5**, et les ennemis deja presents changent de comportement. L'editeur futur
n'aura qu'a modifier ces memes champs. Le fichier decrit chaque parametre.

- **Vue** : `sight_range` (portee), `sight_fov` (champ de vision), `eye_height`, `reaction_time` (intervalle entre deux
  regards). L'ennemi voit une cible s'il est assez proche, si elle est dans son champ de vision ET si aucun obstacle
  (mur, bloc...) ne la cache (rayon de Jolt des yeux vers la cible).
- **Ouie** : chaque action emet un **bruit** avec un volume : tir 1, pas de course 0,5, pas de marche 0,25, atterrissage 0,5,
  objet qui tombe jusqu'a 0,6. Un ennemi l'entend s'il est plus proche que `hearing_range x volume`.
  Marcher est donc plus discret que courir, et un tir s'entend de tres loin.
- **Equipes** (`team`) : deux equipes differentes sont hostiles. Le joueur est l'equipe 0 ; des ennemis d'equipes 1 et 2
  se voient et s'entendent entre eux. Les allies ne s'alertent pas.
- **Cerveau** : inactif (vert) -> alerte si bruit (jaune) -> poursuite si cible vue (rouge) -> recherche si cible perdue
  (orange) : il va au dernier endroit connu (sans "tricher" : il ne suit pas la cible entre deux regards), cherche
  `forget_time` secondes, puis retourne au calme. La couleur de l'ennemi montre son etat ; une bande sombre sur sa face
  avant montre ou il regarde.
- **Deplacement** : il pivote a `turn_speed` vers son but, puis avance (`walk_speed` en alerte, `run_speed` en poursuite).
  Il glisse le long des obstacles, mais il n'y a **pas encore de recherche de chemin** : il va tout droit, donc un mur
  peut le bloquer. Autres modes de deplacement (rampant, volant...) : a venir (champ `Locomotion::type`).
- **Types fournis** : Sentinelle (voit loin, champ etroit, lente), Rodeur (voit peu, entend tout, rapide), Sourd (voit
  normalement, n'entend presque rien). Tu les tues a coups de tir (clic gauche).
- Pas encore : attaque (ils te poursuivent et s'arretent devant toi), recherche de chemin, patrouille.

## Structure du code (src/)
| Fichier | Role |
|---|---|
| `main.cpp` | Point d'entree : cree le moteur et le lance |
| `engine.*` | `Engine` : boucle de jeu, evenements, relie tous les modules |
| `components.h` | Composants ECS (donnees pures) : `Name`, `Transform`, `Spin`, `RigidBody`, `CharacterBody`, `Player`, `Health`, `Lifetime`, `Team`, `Perception`, `Locomotion`, `Brain`, `Enemy`, `MeshRenderer`, `CubeRenderer`, `BoxRenderer` |
| `transform_math.h` | Maths : quaternions, matrice monde d'un `Transform` |
| `scene.*` | `Scene` : registre EnTT, creation d'entites et systemes (animation, physique, rendu) |
| `ai.*` | IA des ennemis : vue (champ + ligne de vue), ouie (bruits), etats, deplacement |
| `enemy_types.*` | Types d'ennemis : donnees pures lues dans `assets/enemies.ini` |
| `audio.*` | `Audio` : miniaudio, sons generes par le code, voix positionnees dans l'espace |
| `physics.*` | `Physics` : moteur physique Jolt (corps en boite, pas fixe), cache l'API de Jolt |
| `window.*` | `Window` : fenetre SDL3, handles natifs, capture de la souris |
| `renderer.*` | `Renderer` : bgfx, shaders integres, dessin du cube / des boites / des modeles (recoit une matrice monde), texte de debug |
| `camera.*` | `Camera` : camera libre (position, regard, matrices vue/projection) |
| `model.*` | `Model` : chargement de modeles 3D (Assimp), buffers GPU et textures |
| `texture.*` | Creation de textures GPU : decodage (stb_image) et mipmaps |
| `../shaders/` | Shaders (.sc), compiles par shaderc pendant le build |

Ordre d'arret important : vider la scene (`Scene::clear`) avant `Physics::shutdown` et `Renderer::shutdown` (les corps
physiques et les buffers GPU des modeles sont liberes a ce moment).

## ECS (EnTT)
- **Entite** : un simple identifiant. **Composant** : des donnees (`components.h`). **Systeme** : une fonction qui
  parcourt les entites ayant certains composants (`scene.cpp`).
- Systemes actuels : `createBodiesSystem`, `aiSystem` (ennemis), `playerSystem`, `syncTransformsSystem` (physique), `spinSystem` (animation des entites
  sans corps physique) et `renderSystem` (Transform + MeshRenderer / CubeRenderer / BoxRenderer).
- `Transform` stocke l'orientation en **quaternion** (x, y, z, w), comme Jolt.
- Pour ajouter un comportement : creer un composant, l'attacher a des entites, ecrire un systeme et l'appeler dans
  `Scene::update` ou `Scene::render`.
