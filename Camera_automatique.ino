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

bool mode_bloque = true;

#include "SR04.h"
SR04 sr04 = SR04(8,7);

#include <Stepper.h> //Stepper
Stepper Stepper (2048, 2, 4, 3, 5);

#include <Servo.h>  //Servo
Servo myservo;
  
float y = 0;
float x = 0;
int button = 0;

int suivi = 0;   // suivi en cours
int compteur = 0;
int amplitude = 5;
int h = 0;
int angle = 0;
byte mesures[2304] = {};
int d1 = 0;            //distance actuelle estimée de l'objet au démarrage du suivi
int d = 0;             //distance réele de l'objet
int Dtest = 0;        //distance en essayant de s'en rapprocher
int pos = 0;           //posiiton relative estimée de l'objet    (1,2,3 et 4 dans le sens des aiguilles d'nue montre)
byte meilleur[2] = {};
byte pos_min[3] = {};              // position minimum du tableau des données (distance, h, angle)

// Déclarations de fonctions (prototypes)
void actualiser_position_min();
void balayage();
void suivre(int h1 = 40, int angle1 = 0);

void setup() {
  Stepper.setSpeed(12);
  myservo.attach(6);
  pinMode(10, INPUT);
  digitalWrite(10, HIGH);
  Serial.begin(9600);
}

void loop() {
  y = analogRead(0);
  x = analogRead(1);
  button = digitalRead(10);
  if (x > 950){ //bas      // Parametrage joystick hauteur
    if (int(h+1) < 60){
      myservo.write(int(h+1));
      h = h + 1;
    }else{}
  }if (x < 40){   //haut
    if (int(h-1) > 0){ 
      myservo.write(int(h-1));
      h = h - 1;
    }else{}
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
  if ((button == 0) && (suivi == 0)){       //balaie puis suit en cas d'appui 
    //balayage();
    mesures[400] = 3;
    suivi = 1;
    actualiser_position_min();
    Serial.println(pos_min[1],pos_min[0]);
    suivre(pos_min[1],pos_min[2]);
  }
  //Serial.print("hauteur :");
  //Serial.println(int(h));
  //Serial.print("angle : ");
  //Serial.println(int(angle));
  delay(10);
}


void actualiser_position_min(){
  pos_min[0] = mesures[0];
  for(int i = 0; i < 2304; i++){
    if (mesures[i] < pos_min[0]){
      int pos_h = i % 7;
      int pos_angle = (i - pos_h) / 7;
      pos_min[0] = mesures[i];
      pos_min[1] = pos_h;
      pos_min[2] = pos_angle;
    }
  }
}

void balayage (){
  suivi = 1;
  // Va à la position -1024
  while (angle > -1024){
    Stepper.step(-1);
    angle = angle - 1;
  }
  myservo.write(-1024);
  h = 0;
  
  // Balayage : 231 positions horizontales, 7 mesures verticales par position
  int index = 0;  // Index pour remplir le tableau mesures[]
  for (int i = 0; i < 231; i++){  // 231 positions horizontales
    for (int y = 0; y < 7; y++){  // 7 mesures verticales par position
      if (index < 2304) {  // Vérifier qu'on ne dépasse pas la taille du tableau
        mesures[index] = sr04.Distance();  // Ajouter la mesure au tableau
        myservo.write(10 * y);  // Ajuster la hauteur du servo
        h = 10 * y;
        index++;  // Incrémenter l'index pour la prochaine mesure
        delay(15);
      }
    }
    Stepper.step(8);  // Déplacer horizontalement
    angle = angle + 8;
  }

  while (angle > 0){      //retour à 0
    Stepper.step(-1);
    angle = angle - 1;
  }
  myservo.write(40);
}

void suivre (int h1, int angle1){
  if (angle1 < angle){
    while (angle > angle1){
      Stepper.step(-1);
      angle = angle - 1;
    }
  }else if (angle1 > angle){
    while (angle < angle1){
      Stepper.step(1);
      angle = angle + 1;
    }
  }
  myservo.write(h1);
  h = h1;
  d1 = sr04.Distance();
  Serial.println(angle);
  Serial.println(h);
  Serial.println(d1);
  button = digitalRead(10);
  Serial.println(button);
  Serial.println(suivi);
  while ((button == 1)&&(suivi == 1)){
    delay(5);
    button = digitalRead(10);
    d = sr04.Distance();
    Serial.print("Distance : ");
    Serial.println(d);
    meilleur[0] = 0;
    meilleur[1] = d;
    if ((d > d1 && d-d1 > 4)){
      if (Dtest < d && Dtest < meilleur[1]){  // Test de position immobiliste
        meilleur[0] = 0;
        meilleur[1] = Dtest;
      }
    }
      
      if (angle +2*amplitude < 1024){                   //tente à gauche
        Stepper.step(2*amplitude);
        Dtest = sr04.Distance();
        delay(5);
      }else{
        Stepper.step(2*amplitude);
        angle = angle+2*amplitude;
        Dtest = sr04.Distance();
        delay(5);
        Stepper.step(angle-2048);
        angle = 2048;
      }
      Serial.print("Gauche : ");
      Serial.println(Dtest);
      if (Dtest < d && Dtest < meilleur[1]){
        meilleur[0] = 4;
        meilleur[1] = Dtest;
      }
    }
    if (angle -2*amplitude > -1024){                   //tente à droite
      Stepper.step(-2*amplitude);
      angle = angle-2*amplitude;
      Dtest = sr04.Distance();
      delay(5);
    }else{
      Stepper.step(-2*amplitude);
      Dtest = sr04.Distance();
      delay(5);
      Stepper.step(angle+2048);
      angle = 2048;
    }
    Serial.print("Droite : ");
    Serial.println(Dtest);
    if (Dtest < d && Dtest < meilleur[1]){
      meilleur[0] = 2;
      meilleur[1] = Dtest;
    }
    
    if (h + amplitude < 80){                   //tente en haut
      myservo.write(h + amplitude);
      Dtest = sr04.Distance();
      Serial.print("Haut : ");
      Serial.println(Dtest);
      delay(15);
      if (Dtest < d && Dtest < meilleur[1]){
        meilleur[0] = 1;
        meilleur[1] = Dtest;
        myservo.write(h-amplitude);
      }
    }else{
      int avant_pos = h;
      myservo.write(80);
      Dtest = sr04.Distance();
      Serial.print("Haut : ");
      Serial.println(Dtest);
      delay(15);
      if (Dtest < d && Dtest < meilleur[1]){  
        meilleur[0] = 1;
        meilleur[1] = Dtest;
        myservo.write(avant_pos);
      }
    }
    if (h - amplitude > 0){                   //tente en bas
      myservo.write(h - amplitude);
      Dtest = sr04.Distance();
      Serial.print("Bas : ");
      Serial.println(Dtest);
      delay(15);
      if (Dtest < d && Dtest < meilleur[1]){
        meilleur[0] = 3;
        meilleur[1] = Dtest;
        myservo.write(h+amplitude);
      }
    }else{
      int avant_pos = h;
      myservo.write(0);
      Dtest = sr04.Distance();
      Serial.print("Bas : ");
      Serial.println(Dtest);
      delay(15);
      if (Dtest < d && Dtest < meilleur[1]){
        meilleur[0] = 3;
        meilleur[1] = Dtest;
        myservo.write(avant_pos);
      }
    }
    Serial.print("meilleur : ");
    if (meilleur[1] < d){
      if (meilleur[0] == 1){
        Serial.println("HAUT");
        if (h+amplitude < 80){
        myservo.write(h+amplitude);
        h = h+amplitude;
        compteur = 0;
        }else{
          myservo.write(80);
          h = 80;
          compteur = 0;
        }
      }else if (meilleur[0] == 2){
        Serial.println("Droite");
        if (angle-5 > -1024){
          Stepper.step(-5);
          angle = angle-5;
          compteur = 0;
        }else{
          Stepper.step(2048);
          angle = 1024;
          compteur = 0;
        }
      }else if (meilleur[0] == 3){
        Serial.println("Bas");
        if (h-5 > 0){
          myservo.write(h-5);
          h = h-5;
          compteur = 0;
        }else{
          myservo.write(0);
          h = 0;
          compteur = 0;
        }
      }else if (meilleur[0] == 4){
        Serial.println("Gauche");
        if (angle+5 < 1024){
          Stepper.step(5);
          angle = angle+5;
          compteur = 0;
        }else{
          Stepper.step(-2048);
          angle = -1024;
          compteur = 0;
        }
      }else if (meilleur[0] == 0){
        Serial.println("NE pas bouger");
        compteur = compteur + 1;
      }
      if (compteur > 2){
        amplitude = amplitude + 5;
        compteur = 0;
      }
    }
    delay(500);
    if (button == 0){
      suivi = 0;
      delay(2000);
    }

  suivi = 0;
}