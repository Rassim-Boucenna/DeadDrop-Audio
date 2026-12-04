#  MiracleVE — Plateforme P2P de recharge pour véhicules électriques (MVP)

**MiracleVE** est un Proof of Concept (PoC) d'application web et mobile permettant de mettre en relation des particuliers disposant de bornes de recharge privées (**Hôtes**) avec des conducteurs de véhicules électriques (**Conducteurs**) souhaitant recharger leur véhicule à moindre coût et sans attente.

>  *Ce projet s'inspire d'une réflexion entrepreneuriale autour de la mobilité électrique, mais est développé ici exclusivement comme un terrain de jeu technique et collaboratif pour pratiquer Git en équipe, concevoir une architecture propre et valider les objectifs du dépôt.*

---

##  Objectifs pédagogiques & techniques

L'objectif n'est pas de livrer un produit commercial fini, mais de construire un **MVP (Minimum Viable Product)** propre, modulaire et bien testé en appliquant les bonnes pratiques de développement collaboratif :

* **Workflow Git rigoureux :** 1 issue = 1 branche (`projects/miracleve/<sujet>`) = 1 idée par commit = petite Pull Request facile à relire.
* **Architecture & Sécurité :** Conception d'une API REST sécurisée (authentification, gestion des rôles Hôte/Conducteur, validation des entrées).
* **Logique métier :** Recherche géolocalisée de bornes, compatibilité des prises, gestion des créneaux de réservation et simulation du calcul de commission.
* **Qualité & CI :** Tests unitaires/d'intégration et revues de code constructives entre membres de l'équipe.

---

##  Stack Technique (À définir ensemble)

Les choix technologiques sont ouverts et seront validés collectivement via les premières *Issues* du projet :

* **Backend / API :** *(ex. Python FastAPI, Node.js/Express ou Go)*
* **Base de données :** *(ex. PostgreSQL + PostGIS pour la géolocalisation, ou SQLite pour le prototypage rapide)*
* **Frontend :** *(ex. React / Next.js ou Vue.js)*
* **Conteneurisation :** Docker & Docker Compose pour lancer l'environnement en une commande.

---

##  Structure prévisionnelle du dossier

```text
projects/miracleve/
├── backend/            # API REST, modèles de données, logique de réservation & sécurité
├── frontend/           # Interface utilisateur (carte, recherche, profils, réservations)
├── docs/               # Schémas d'architecture, MCD/MLD base de données, spécifications API
├── docker-compose.yml  # Environnement de développement local
└── README.md           # Documentation principale du projet
```

---

## 🚀 Démarrage rapide (Installation locale)

*(À compléter une fois le squelette du projet et le `docker-compose.yml` initialisés)*

```bash
# 1. Cloner le dépôt de la classe
git clone git@github.com:x0ne-training/ESGI-3SI-1-2027.git
cd ESGI-3SI-1-2027/projects/miracleve

# 2. Lancer l'environnement de développement
docker compose up --build
```

---

## 🤝 Comment contribuer ?

Toutes les décisions techniques sont prises ensemble. Pour contribuer tout en respectant les règles du dépôt de la classe :

1. **Choisir ou créer une Issue :** Assigne-toi une *Issue* existante liée à `MiracleVE` ou ouvre en une nouvelle pour proposer une fonctionnalité ou un choix technique.
2. **Créer une branche dédiée depuis `main` à jour :**
   ```bash
   git switch main
   git pull origin main
   git switch -c projects/miracleve/<nom-de-la-tache>
   ```
3. **Commiter par petites étapes atomiques :**
   ```bash
   git commit -m "projects: <description courte et claire du changement>"
   ```
4. **Rebaser et ouvrir une Pull Request :**
   ```bash
   git pull --rebase origin main
   git push -u origin projects/miracleve/<nom-de-la-tache>
   ```
   * Mentionne `Closes #<numéro_issue>` dans la description de la PR.
   * Indique comment tester ta modification.
   * Demande une relecture à un membre de l'équipe (et pense à relire les PR des autres !).

