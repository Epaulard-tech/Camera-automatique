/*
LED
#define PIN_RED 13
#define PIN_BLUE 11
#define PIN_GREEN 12

setup;
pinMode(PIN_RED, OUTPUT);
pinMode(PIN_GREEN, OUTPUT);
pinMode(PIN_BLUE, OUTPUT);
digitalWrite(PIN_RED, HIGH);
digitalWrite(PIN_GREEN, LOW);
digitalWrite(PIN_BLUE, LOW);

analogWrite(PIN_BLUE, 20);
*/

/*
NOUVELLE APPROCHE DU SUIVI AUTOMATIQUE - DESCENTE DE GRADIENT

Cette version utilise un algorithme de descente de gradient pour un suivi plus intelligent :

PRINCIPES :
- Calcul simultané du gradient dans toutes les directions (haut/bas/gauche/droite)
- Déplacement optimisé vers le minimum de distance (objet le plus proche)
- Prédiction du mouvement basée sur l'historique des positions
- Lissage des mesures pour réduire le bruit du capteur ultrasons
- États dynamiques : recherche initiale → suivi actif → prédiction → stabilisation

COMMANDES :
- Joystick : contrôle manuel de l'angle et la hauteur
- Bouton : bascule entre mode manuel et suivi automatique

CONFIGURATION :
- recherche_active : activer/désactiver le balayage initial (true par défaut)
- GRADIENT_STEP : amplitude des tests de gradient (3 par défaut)
- HISTORY_SIZE : taille de l'historique pour la prédiction (5 positions)
- SMOOTHING_FACTOR : lissage des mesures (0.7 = 70% historique, 30% nouveau)
- PREDICTION_WEIGHT : poids de la prédiction vs position actuelle (0.3)
- Limites étendues : angle ±1024 (tour complet), hauteur 0-80
*/

//STEPPER
/*
#include <Stepper.h>
Stepper NOM (32, 2, 3, 4, 5);
setup : 
NOM.setSpeed(450);
use:
NOM.step(-400);
*/

//SERVO
/*
#include <Servo.h>
Servo myservo;
setup : myservo.attach(6);
myservo.write(X); 
avec X 90 pour 90°
*/

//PIR
/*
setup : pinMode(PIN, INPUT);
variable = digitalRead(PIN);
*/

//IR
/*
#include "SR04.h"
SR04 sr04 = SR04(8,9);
use:
variable = sr04.Distance();
*/

//JOYSTICK
/*
setup : pinMode(10, INPUT);
        digitalWrite(10, HIGH);
y = analogRead();
x  = analogRead();
button = digitalRead(10);
*/

bool mode_bloque = false;

#include "SR04.h"
SR04 sr04 = SR04(8,7);

#include <Stepper.h> //Stepper
Stepper Stepper (2048, 2, 4, 3, 5);

#include <Servo.h>  //Servo
Servo myservo;

float y = 0;
float x = 0;
int button = 0;

// NOUVELLE APPROCHE : Suivi par descente de gradient avec prédiction
int suivi = 0;   // suivi en cours
int h = 40;      // hauteur actuelle (position centrale par défaut)
int angle = 0;   // angle actuel

// Configuration du système
bool recherche_active = true;  // Activer/désactiver la recherche initiale par balayage
#define ANGLE_MAX 1024         // Limite maximale d'angle (±1024 = tour complet)
#define ANGLE_MIN -1024        // Limite minimale d'angle

// Paramètres du gradient descent
#define HISTORY_SIZE 5
#define GRADIENT_STEP 3
#define PREDICTION_WEIGHT 0.3
#define SMOOTHING_FACTOR 0.7

// Historique des positions pour la prédiction
struct Position {
  int angle;
  int hauteur;
  int distance;
  unsigned long timestamp;
};

Position historique[HISTORY_SIZE];
int index_historique = 0;

// Moyennes mobiles pour réduire le bruit
float distance_smooth = 0;
float gradient_angle = 0;
float gradient_hauteur = 0;

// État du système de suivi
enum EtatSuivi {
  RECHERCHE_INITIALE,
  SUIVI_ACTIF,
  PREDICTION_MOUVEMENT,
  STABILISATION
};

EtatSuivi etat_suivi = RECHERCHE_INITIALE;

// Déclarations de fonctions (prototypes)
void initialiser_suivi();
void mettre_a_jour_historique(int angle, int hauteur, int distance);
void calculer_gradient();
void appliquer_deplacement_gradient();
void prediction_mouvement();
float moyenne_mobile_distance(int nouvelle_distance);
void recherche_initiale();

void setup() {
  Stepper.setSpeed(12);
  myservo.attach(6);
  pinMode(10, INPUT);
  digitalWrite(10, HIGH);
  Serial.begin(9600);
}

void loop() {
  // Lecture des entrées joystick
  y = analogRead(0);
  x = analogRead(1);
  button = digitalRead(10);

  if (x > 950){ //bas      // Parametrage joystick hauteur
    if (h + 1 < 80){
      myservo.write(h + 1);
      h = h + 1;
    }
  } else if (x < 40){   //haut
    if (h - 1 > 0){
      myservo.write(h - 1);
      h = h - 1;
    }
  }

  if (mode_bloque == true){         //Parametrage joystick angle, version qui bloque
    if (y > 950){ //gauche
      if ((angle+5) < 1024){
        Stepper.step(5);
        angle = angle + 5;
      }else{}
    }if (y < 40){  //Droite
        if ((angle-5) > -1024){ 
          Stepper.step(-5);
          angle = angle -5;
        }else{}
    }
  }else{
    if (y < 40) {      //Parametrage joystick angle, version qui fait le tour automatiquement
      Stepper.step(-5);
      angle -= 5;
      if (angle < -1024) {
        angle += 2048;
        Stepper.step(2048);
      }
    }else if (y > 950) {  // droite
      Stepper.step(+5);
      angle += 5;
      if (angle > 1024) {
        angle -= 2048;
        Stepper.step(-2048);
      }
    }
  }

  // Démarrage/arrêt du suivi automatique
  if (button == 0 && suivi == 0) {
    // Démarrer le suivi automatique
    initialiser_suivi();
    suivi = 1;
    etat_suivi = RECHERCHE_INITIALE;
    Serial.println("Debut du suivi automatique");
  } else if (button == 0 && suivi == 1) {
    // Arrêter le suivi automatique
    suivi = 0;
    etat_suivi = RECHERCHE_INITIALE;
    Serial.println("Arret du suivi automatique");
    delay(500); // Anti-rebond
  }

  // Logique de suivi automatique basée sur la descente de gradient
  if (suivi == 1) {
    int distance_actuelle = sr04.Distance();

    // Appliquer le lissage pour réduire le bruit
    distance_smooth = moyenne_mobile_distance(distance_actuelle);

    // Mettre à jour l'historique pour la prédiction
    mettre_a_jour_historique(angle, h, distance_smooth);

    switch(etat_suivi) {
      case RECHERCHE_INITIALE:
        recherche_initiale();
        break;

      case SUIVI_ACTIF:
        calculer_gradient();
        appliquer_deplacement_gradient();
        break;

      case PREDICTION_MOUVEMENT:
        prediction_mouvement();
        break;

      case STABILISATION:
        // L'objet est stabilisé, petite vérification périodique
        if (millis() % 2000 < 100) { // Toutes les 2 secondes
          calculer_gradient();
          if (abs(gradient_angle) > 1 || abs(gradient_hauteur) > 1) {
            etat_suivi = SUIVI_ACTIF;
          }
        }
        break;
    }

    // Affichage debug
    Serial.print("Etat: ");
    Serial.print(etat_suivi);
    Serial.print(" | Distance: ");
    Serial.print(distance_smooth);
    Serial.print(" | Angle: ");
    Serial.print(angle);
    Serial.print(" | Hauteur: ");
    Serial.println(h);
  }

  delay(30); // Boucle plus rapide pour un suivi plus réactif
}


// ================= NOUVELLES FONCTIONS POUR LE SUIVI PAR DESCENTE DE GRADIENT =================

// Initialisation du système de suivi
void initialiser_suivi() {
  // Réinitialiser l'historique
  index_historique = 0;
  distance_smooth = 0;

  // Position de départ centrale
  myservo.write(40);
  h = 40;

  // Aller rapidement à l'angle 0
  if (angle != 0) {
    int pas_necessaires = -angle; // Pour aller à 0
    // Limitation à ±100 pas maximum pour éviter les mouvements trop longs
    pas_necessaires = constrain(pas_necessaires, -100, 100);
    Stepper.step(pas_necessaires);
    angle += pas_necessaires;
  }

  // Attendre la stabilisation
  delay(500);

  Serial.println("Systeme de suivi initialise");
}

// Mise à jour de l'historique des positions pour la prédiction
void mettre_a_jour_historique(int angle_actuel, int hauteur_actuelle, int distance_actuelle) {
  historique[index_historique].angle = angle_actuel;
  historique[index_historique].hauteur = hauteur_actuelle;
  historique[index_historique].distance = distance_actuelle;
  historique[index_historique].timestamp = millis();

  index_historique = (index_historique + 1) % HISTORY_SIZE;
}

// Calcul de la moyenne mobile pour réduire le bruit des mesures
float moyenne_mobile_distance(int nouvelle_distance) {
  static float historique_distances[HISTORY_SIZE];
  static int index_distance = 0;
  static bool initialise = false;

  if (!initialise) {
    // Initialisation avec la première valeur
    for (int i = 0; i < HISTORY_SIZE; i++) {
      historique_distances[i] = nouvelle_distance;
    }
    initialise = true;
    return nouvelle_distance;
  }

  // Ajouter la nouvelle mesure
  historique_distances[index_distance] = nouvelle_distance;
  index_distance = (index_distance + 1) % HISTORY_SIZE;

  // Calculer la moyenne
  float somme = 0;
  for (int i = 0; i < HISTORY_SIZE; i++) {
    somme += historique_distances[i];
  }

  return somme / HISTORY_SIZE;
}

// Calcul du gradient dans toutes les directions simultanément
void calculer_gradient() {
  int distance_centre = sr04.Distance();
  delay(10);

  // Test des directions : haut, bas, gauche, droite
  int distances_test[4];

  // Test haut
  myservo.write(min(80, h + GRADIENT_STEP));
  delay(10);
  distances_test[0] = sr04.Distance(); // haut
  myservo.write(h); // retour

  // Test bas
  myservo.write(max(0, h - GRADIENT_STEP));
  delay(10);
  distances_test[1] = sr04.Distance(); // bas
  myservo.write(h); // retour

  // Test gauche (angle positif)
  if (angle + GRADIENT_STEP < 1024) {
    Stepper.step(GRADIENT_STEP);
    delay(10);
    distances_test[2] = sr04.Distance(); // gauche
    Stepper.step(-GRADIENT_STEP); // retour
  } else {
    // Gestion du wrap-around
    Stepper.step(GRADIENT_STEP);
    delay(10);
    distances_test[2] = sr04.Distance();
    Stepper.step(-GRADIENT_STEP + 2048); // retour en passant par 0
  }

  // Test droite (angle négatif)
  if (angle - GRADIENT_STEP > -1024) {
    Stepper.step(-GRADIENT_STEP);
    delay(10);
    distances_test[3] = sr04.Distance(); // droite
    Stepper.step(GRADIENT_STEP); // retour
  } else {
    // Gestion du wrap-around
    Stepper.step(-GRADIENT_STEP);
    delay(10);
    distances_test[3] = sr04.Distance();
    Stepper.step(GRADIENT_STEP - 2048); // retour en passant par 0
  }

  // Calcul des gradients (différences de distance)
  // Un gradient positif signifie que la distance augmente dans cette direction
  // donc l'objet est plus proche si le gradient est négatif
  gradient_hauteur = (distances_test[0] - distances_test[1]) / (2.0 * GRADIENT_STEP);
  gradient_angle = (distances_test[2] - distances_test[3]) / (2.0 * GRADIENT_STEP);

  // Normalisation et lissage
  gradient_hauteur = gradient_hauteur * SMOOTHING_FACTOR + gradient_hauteur * (1 - SMOOTHING_FACTOR);
  gradient_angle = gradient_angle * SMOOTHING_FACTOR + gradient_angle * (1 - SMOOTHING_FACTOR);
}

// Application du déplacement basé sur le gradient calculé
void appliquer_deplacement_gradient() {
  static unsigned long dernier_deplacement = 0;
  static int stabilite_compteur = 0;

  // Limiter la fréquence des déplacements
  if (millis() - dernier_deplacement < 100) {
    return;
  }

  // Calculer les déplacements optimaux
  int deplacement_angle = round(gradient_angle * GRADIENT_STEP * 2);
  int deplacement_hauteur = round(gradient_hauteur * GRADIENT_STEP * 2);

  // Appliquer des limites plus permissives pour l'angle
  deplacement_angle = constrain(deplacement_angle, -20, 20); // Limites augmentées
  deplacement_hauteur = constrain(deplacement_hauteur, -8, 8); // Limites légèrement augmentées

  // Seulement déplacer si le mouvement est significatif
  bool mouvement_significatif = abs(deplacement_angle) > 1 || abs(deplacement_hauteur) > 1;

  if (mouvement_significatif) {
    // Appliquer le déplacement en hauteur
    if (deplacement_hauteur != 0) {
      int nouvelle_hauteur = constrain(h + deplacement_hauteur, 0, 80);
      myservo.write(nouvelle_hauteur);
      h = nouvelle_hauteur;
    }

    // Appliquer le déplacement en angle
    if (deplacement_angle != 0) {
      int nouvel_angle = angle + deplacement_angle;

      // Gestion du wrap-around pour l'angle
      if (nouvel_angle > 1024) {
        nouvel_angle -= 2048;
        Stepper.step(deplacement_angle - 2048);
      } else if (nouvel_angle < -1024) {
        nouvel_angle += 2048;
        Stepper.step(deplacement_angle + 2048);
      } else {
        Stepper.step(deplacement_angle);
      }

      angle = nouvel_angle;
    }

    stabilite_compteur = 0;
    etat_suivi = SUIVI_ACTIF;
    dernier_deplacement = millis();

    Serial.print("Deplacement - Angle: ");
    Serial.print(deplacement_angle);
    Serial.print(" | Hauteur: ");
    Serial.println(deplacement_hauteur);

  } else {
    // Pas de mouvement significatif
    stabilite_compteur++;
    if (stabilite_compteur > 5) {
      etat_suivi = STABILISATION;
      Serial.println("Stabilisation atteinte");
    }
  }
}

// Prédiction du mouvement de l'objet basée sur l'historique
void prediction_mouvement() {
  if (index_historique < 2) return; // Pas assez d'historique

  // Calculer la vitesse moyenne récente
  int dernier_index = (index_historique - 1 + HISTORY_SIZE) % HISTORY_SIZE;
  int avant_dernier_index = (index_historique - 2 + HISTORY_SIZE) % HISTORY_SIZE;

  unsigned long delta_t = historique[dernier_index].timestamp - historique[avant_dernier_index].timestamp;
  if (delta_t == 0) delta_t = 1; // Éviter division par zéro

  float vitesse_angle = (float)(historique[dernier_index].angle - historique[avant_dernier_index].angle) / delta_t;
  float vitesse_hauteur = (float)(historique[dernier_index].hauteur - historique[avant_dernier_index].hauteur) / delta_t;

  // Prédire la prochaine position
  int prediction_angle = round(angle + vitesse_angle * 500); // Prédiction sur 500ms
  int prediction_hauteur = round(h + vitesse_hauteur * 500);

  // Appliquer la prédiction avec un poids réduit
  int angle_pred = round(angle * (1 - PREDICTION_WEIGHT) + prediction_angle * PREDICTION_WEIGHT);
  int hauteur_pred = round(h * (1 - PREDICTION_WEIGHT) + prediction_hauteur * PREDICTION_WEIGHT);

  // Appliquer les limites
  hauteur_pred = constrain(hauteur_pred, 0, 80);
  angle_pred = constrain(angle_pred, -1024, 1024);

  // Se déplacer vers la position prédite
  if (abs(angle_pred - angle) > 2) {
    int diff_angle = angle_pred - angle;
    if (diff_angle > 0) {
      Stepper.step(min(diff_angle, 5));
      angle += min(diff_angle, 5);
    } else {
      Stepper.step(max(diff_angle, -5));
      angle += max(diff_angle, -5);
    }
  }

  if (abs(hauteur_pred - h) > 1) {
    myservo.write(hauteur_pred);
    h = hauteur_pred;
  }

  etat_suivi = SUIVI_ACTIF;
}

// Recherche initiale : trouver un objet dans le champ de vision
void recherche_initiale() {
  static int etape_recherche = 0;
  static unsigned long debut_recherche = 0;

  // Si la recherche est désactivée, passer directement au suivi actif
  if (!recherche_active) {
    etat_suivi = SUIVI_ACTIF;
    Serial.println("Recherche desactivee, debut du suivi direct");
    return;
  }

  if (debut_recherche == 0) {
    debut_recherche = millis();
  }

  // Balayage rapide pour trouver un objet
  int distance = sr04.Distance();

  if (distance < 200 && distance > 5) { // Objet détecté à portée raisonnable
    etat_suivi = SUIVI_ACTIF;
    Serial.println("Objet detecte, debut du suivi");
    return;
  }

  // Balayage systématique sur un tour complet
  switch(etape_recherche) {
    case 0: // Aller à gauche
      if (angle > -512) {
        Stepper.step(-10);
        angle -= 10;
      } else {
        etape_recherche = 1;
      }
      break;

    case 1: // Balayer de gauche à droite
      if (angle < 512) {
        Stepper.step(20);
        angle += 20;
      } else {
        etape_recherche = 2;
      }
      break;

    case 2: // Balayer en hauteur
      if (h < 70) {
        myservo.write(h + 10);
        h += 10;
        etape_recherche = 0; // Recommencer le balayage horizontal
      } else {
        // Recherche terminée sans succès, retour rapide à la position centrale
        if (angle != 0) {
          int pas_retour = -angle; // Pour aller à 0
          pas_retour = constrain(pas_retour, -150, 150); // Limitation de sécurité augmentée
          Stepper.step(pas_retour);
          angle += pas_retour;
        }
        myservo.write(40);
        h = 40;
        etat_suivi = SUIVI_ACTIF; // Passer quand même en mode suivi
        Serial.println("Recherche terminee, position centrale");
      }
      break;
  }

  delay(30); // Délai réduit pour accélérer la recherche
}