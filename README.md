# DeadDrop-Audio

**Transmission acoustique hors-bande (*air-gap*) en C pur et preuve de concept d'authentification par défi cryptographique.**

---

## Présentation du projet

En explorant des pistes de communication sans fil alternatives au Wi-Fi, au Bluetooth ou aux liaisons radio classiques, le son s'est imposé comme un vecteur sous-exploité, en particulier dans le domaine de la sécurité. Nos appareils du quotidien (smartphones, ordinateurs portables, microphones et haut-parleurs) sont déjà capables de produire et capter des signaux acoustiques, y compris sur des plages de fréquences peu audibles ou situées hors des usages courants. C'est à partir d'expérimentations concrètes sur ce canal qu'est né **DeadDrop-Audio**.

Le cœur du projet repose sur un programme en **C pur** capable de transformer un message texte en signal audio enregistré au format `.wav`, puis de le capter et le décoder en temps réel depuis le microphone. Une première couche de représentation binaire (notamment en *little-endian*) pose les bases du codage et du décodage des trames, avant d'être complétée par un mécanisme lié à une clé de chiffrement/déchiffrement (`--key`). Cette clé permet de sécuriser l'échange en rendant la répartition et le positionnement des données dans le signal sonore dynamiques et difficiles à tracer ou exploiter sans elle.

Pour fonctionner dans des environnements réels soumis au bruit ambiant, l'écoute et l'analyse du signal ciblent des bandes de fréquences précises mais suffisamment calibrées pour maintenir une détection fiable tout en filtrant les parasites et en nettoyant les caractères indésirables à la sortie.

Les grands services grand public laissant très peu de latitude pour greffer des méthodes d'authentification non standards — et le contournement consistant à simuler une frappe clavier exposant le secret à un *keylogger* ou à un logiciel malveillant — le projet intègre un scénario d'authentification par défi aléatoire (*challenge-response*) adossé à un portail de démonstration local. L'objectif est de traiter la logique directement dans l'exécutable et le processus de vérification plutôt que de faire transiter un mot de passe statique par le clavier, tout en limitant les risques de rejeu grâce au caractère aléatoire du défi.

À terme, ce type d'approche ouvre des pistes pour des échanges *air-gap* sans Wi-Fi, Bluetooth ni câbles, le contrôle d'accès de proximité ou la sécurisation de zones sensibles, à condition de l'associer à des primitives cryptographiques éprouvées et à d'autres couches de défense. Comme toute preuve de concept, sa robustesse reste dépendante de la qualité acoustique de l'environnement et de l'intégrité du système hôte qui exécute le décodage.

---

## Problématique et réponse apportée

* **Le problème :** Les communications sans fil classiques (Wi-Fi, Bluetooth, radio) exposent les échanges à l'interception réseau, tandis que les contournements d'authentification par frappe clavier simulée exposent les secrets aux *keyloggers* et malwares locaux, et que les grands services imposent des méthodes rigides.
* **La solution :** **DeadDrop-Audio** exploite le canal acoustique des haut-parleurs et microphones pour transporter des données hors-bande (*air-gap*) avec une clé dynamique et une vérification par défi aléatoire, limitant le rejeu et l'exposition clavier tout en restant lisible malgré le bruit ambiant.

---

## Architecture du dépôt

```text
DeadDrop-Audio/
├── deaddrop          # Binaire principal en C pour l'encodage (.wav) et le décodage audio
├── src/
│   └── ui.c          # Interface TUI interactive en C basée sur ncurses (pilotage, encodage, écoute)
├── server.py         # Serveur web mobile pour saisir un message, générer le .wav et le diffuser
└── web_auth_poc.py   # Portail web local de démonstration pour l'authentification par défi aléatoire
```
Stack technique et prérequis

    Langages & Bibliothèques : C pur (gcc, -lm, ncurses), Python 3 (server.py, web_auth_poc.py)

    Outils audio système (Linux / ALSA) : aplay, arecord

    Réseau (optionnel pour le mode mobile) : Partage de connexion mobile (hotspot) ou réseau local (LAN) pour joindre le serveur web depuis un smartphone

Compilation et utilisation
1. Compilation du projet en C
Bash

gcc -Wall -Wextra -Werror -O2 src/*.c -o deaddrop -lncurses -lm

2. Lancement de l'interface interactive (TUI)
Bash

./deaddrop

3. Encodage et décodage en ligne de commande (CLI)

Générer un fichier audio .wav à partir d'un message et d'une clé :
Bash

./deaddrop encode "MESSAGE" out.wav --key "MA_CLE"

Écouter et décoder un flux audio en direct depuis le microphone :
Bash

arecord -q -f S16_LE -r 44100 -c 1 -t raw | ./deaddrop decode - --key "MA_CLE"

4. Connexion au serveur web mobile

    Vérifier l'adresse IP active de la machine hôte sur le hotspot ou le réseau local :
    Bash

    ip a

    Lancer le serveur web mobile et ouvrir http://<IP_DU_PC>:8080 depuis le navigateur du smartphone pour saisir un message, générer le .wav et le diffuser vers le PC.

5. Preuve de concept d'authentification web locale (Challenge-Response)

    Démarrer le portail de démonstration local :
    Bash

    python3 web_auth_poc.py

    Ouvrir http://localhost:8090 dans le navigateur.

    Générer le fichier .wav correspondant à la réponse attendue au défi affiché.

    Cliquer sur le bouton de vérification et diffuser le signal sonore vers le microphone du PC.

Feuille de route et étapes de réalisation

    Exploration du canal acoustique : Étude de la transmission hors-bande (air-gap) via haut-parleurs et microphones sur du matériel standard.

    Moteur bas niveau en C pur : Conception de l'encodeur et du décodeur (.wav, trames binaires little-endian, filtrage du bruit et nettoyage des caractères parasites).

    Sécurisation et interfaces : Ajout du chiffrement et du positionnement dynamique piloté par clé (--key), création du serveur web mobile (server.py) et de l'interface TUI ncurses (src/ui.c).

    Preuve de concept d'authentification : Développement du scénario par défi aléatoire (challenge-response) sur un portail local sans simulation de frappe clavier.

Démonstration et scénarios de test

Lors de la démonstration finale, le système valide les points suivants :

    Transfert de bout en bout : Encodage d'un message ou d'une réponse au défi depuis le smartphone, diffusion acoustique, puis décodage et validation en direct sur le PC.

    Résilience environnementale : Test de résistance au bruit ambiant lors de la capture microphone.

    Contrôle de sécurité : Rejet systématique d'un jeton rejoué (défi expiré/déjà utilisé) ou erroné (mauvaise clé --key ou réponse invalide).

Limites à garder en tête

    Sensibilité physique : La portée et la fiabilité dépendent de la qualité des haut-parleurs/microphones et du niveau de bruit ambiant.

    Modèle de menace : La sécurité globale reste conditionnée à l'intégrité du système hôte qui exécute le binaire de décodage.

Bilan et apprentissages

Ce projet m'a permis d'approfondir la programmation en C bas niveau (traitement du signal audio, manipulation binaire en little-endian, gestion des flux d'entrées/sorties et conception d'une interface terminal avec ncurses) ainsi que l'interopérabilité entre un binaire C, des scripts web Python et les outils audio système ALSA.

Sur le plan de la sécurité informatique, j'ai pu mesurer concrètement l'intérêt d'un canal hors-bande et d'un mécanisme de défi aléatoire contre les attaques par rejeu, tout en identifiant les contraintes réelles du terrain : sensibilité acoustique au matériel et à l'environnement, nécessité d'éviter l'exposition des secrets via des frappes clavier simulées, et dépendance critique envers l'intégrité de la machine réceptrice. Enfin, ce développement m'a appris à structurer une démarche itérative rigoureuse, du prototype fonctionnel jusqu'à une démonstration claire de ses apports et de ses limites.
