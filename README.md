DeadDrop-Audio - Transmission acoustique hors-bande (air-gap) en C pur et preuve de concept d'authentification par defi cryptographique.

Description detaillee :
En explorant des pistes de communication sans fil alternatives au Wi-Fi, au Bluetooth ou aux liaisons radio classiques, le son s'est impose comme un vecteur sous-exploite, en particulier dans le domaine de la securite. Nos appareils du quotidien (smartphones, ordinateurs portables, micros et haut-parleurs) sont deja capables de produire et capter des signaux acoustiques y compris sur des plages de frequences peu audibles ou situees hors des usages courants. C'est a partir d'experimentations concretes sur ce canal qu'est ne DeadDrop-Audio.

Le coeur du projet repose sur un programme en C pur capable de transformer un message texte en signal audio enregistre au format .wav, puis de le capter et le decoder en temps reel depuis le microphone. Une premiere couche de representation binaire (notamment en little-endian) pose les bases du codage et du decodage des trames, avant d'etre completee par un mecanisme lie a une cle de chiffrement / dechiffrement (--key). Cette cle permet de securiser l'echange en rendant la repartition et le positionnement des donnees dans le signal sonore dynamiques et difficiles a tracer ou exploiter sans la cle.

Pour fonctionner dans des environnements reels soumis au bruit ambiant, l'ecoute et l'analyse du signal ciblent des bandes de frequences precises mais suffisamment calibrees pour maintenir une detection fiable tout en filtrant les parasites et en nettoyant les caracteres indesirables a la sortie.

Les grands services grand public laissant tres peu de latitude pour greffer des methodes d'authentification non standards, et le contournement consistant a simuler une frappe clavier exposant le secret a un keylogger ou a un logiciel malveillant, le projet integre un scenario d'authentification par defi aleatoire (challenge-response) adosse a un portail de demonstration local. L'objectif est de traiter la logique directement dans l'executable / le processus de verification plutot que de faire transiter un mot de passe statique par le clavier, tout en limitant les risques de rejeu grace au caractere aleatoire du defi.

A terme, ce type d'approche ouvre des pistes pour des echanges air-gap sans Wi-Fi, Bluetooth ni cables, le controle d'acces de proximite ou la securisation de zones sensibles, a condition de l'associer a des primitives cryptographiques eprouvees et a d'autres couches de defense. Comme toute preuve de concept, sa robustesse reste dependante de la qualite acoustique de l'environnement et de l'integrite du systeme hote qui execute le decodage.

Probleme que je resoud :
Les communications sans fil classiques (Wi-Fi, Bluetooth, radio) exposent les echanges a l'interception reseau, tandis que les contournements d'authentification par frappe clavier simulee exposent les secrets aux keyloggers et malwares locaux, et que les grands services imposent des methodes rigides. DeadDrop-Audio exploite le canal acoustique des haut-parleurs et microphones pour transporter des donnees hors-bande (air-gap) avec une cle dynamique et une verification par defi aleatoire, limitant le rejeu et l'exposition clavier tout en restant lisible malgre le bruit ambiant.

Architecture du depot :
- ./deaddrop : binaire principal en C pour l'encodage (.wav) et le decodage audio.
- src/ui.c : interface TUI interactive en C basee sur ncurses (pilotage du serveur, encodage/lecture, ecoute/decodage).
- server.py : serveur web mobile permettant de saisir un message, generer le .wav et le diffuser depuis un telephone.
- web_auth_poc.py : portail web local de demonstration pour l'authentification par defi aleatoire (challenge-response).

Compilation et utilisation :
Compilation du projet en C :
gcc -Wall -Wextra -Werror -O2 src/*.c -o deaddrop -lncurses -lm

Lancement de l'interface TUI :
./deaddrop

Encodage et decodage en ligne de commande :
./deaddrop encode "MESSAGE" out.wav --key "MA_CLE"
arecord -q -f S16_LE -r 44100 -c 1 -t raw | ./deaddrop decode - --key "MA_CLE"

Connexion au serveur web mobile (verifier l'adresse IP active avec ip a sur le hotspot ou le reseau local) :
ip a
Ouvrir ensuite http://<IP_DU_PC>:8080 sur le telephone.

Preuve de concept d'authentification web locale :
python3 web_auth_poc.py
Ouvrir http://localhost:8090, generer le .wav correspondant a la reponse attendue affichee, cliquer sur le bouton de verification et diffuser le son vers le microphone du PC.

Plan :
Etapes du projet :
1. Explorer le canal acoustique hors-bande (air-gap) via haut-parleurs et microphones sur du materiel standard.
2. Concevoir l'encodeur et le decodeur en C pur (.wav, trames binaires little-endian, filtrage bruit et caracteres parasites).
3. Ajouter le chiffrement/positionnement dynamique pilote par cle (--key), le serveur web mobile (server.py) et l'interface TUI ncurses (src/ui.c).
4. Developper la preuve de concept d'authentification par defi aleatoire (challenge-response) sur un portail local sans frappe clavier simulee.

Infos utiles :
- Stack : C pur (gcc -Wall -Wextra -Werror -O2 -lm, ncurses), Python (server.py), outils audio ALSA (aplay, arecord).
- Reseau : partage de connexion mobile (hotspot) ou reseau local pour joindre le serveur web mobile.
- Limites a garder en tete : sensibilite au bruit/materiel audio et securite conditionnee a l'integrite du systeme hote.

Ce que je montre a la fin :
- L'encodage d'un message ou d'une reponse au defi depuis le smartphone, la diffusion acoustique, puis le decodage et la validation en direct sur le PC, avec test de resistance au bruit et rejet d'un jeton rejoue ou errone.

Resume et apprentissages :
DeadDrop-Audio est un systeme de communication sans fil hors-bande (air-gap) qui utilise le son emis par un haut-parleur et capte par un microphone pour transferer des donnees entre appareils, sans passer par le Wi-Fi, le Bluetooth ou un cable. Ecrit en C pur, le coeur du programme encode des messages en signaux sonores enregistres au format .wav (avec une base binaire en little-endian et un mecanisme lie a une cle --key pour rendre le positionnement dans le signal moins previsible), puis decode en direct le flux audio recu avec filtrage du bruit ambiant et des caracteres parasites. Un serveur web mobile (server.py) et une interface TUI en C (src/ui.c avec ncurses) facilitent l'envoi depuis un smartphone et le pilotage sur le poste. Le projet integre egalement une preuve de concept d'authentification par defi aleatoire (challenge-response) sur un portail local afin de valider un jeton ponctuel sans simuler de frappe clavier.

Ce projet m'a permis d'approfondir la programmation en C bas niveau (traitement de signal audio, manipulation binaire, gestion des entrees/sorties et conception d'une interface ncurses) ainsi que l'integration d'un outil C avec un script web et des commandes audio systeme. Sur le plan de la securite, j'ai compris l'interet d'un canal hors-bande et d'un defi aleatoire contre le rejeu, mais aussi ses limites concretes : sensibilite acoustique au bruit et au materiel, necessite de ne pas exposer un secret via des frappes clavier simulees, et dependance a l'integrite du systeme hote. Enfin, j'ai appris a structurer une demarche iterative, du prototype fonctionnel jusqu'a une demonstration claire de ses apports et de ses contraintes.
