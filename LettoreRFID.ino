#include <SPI.h>
#include <MFRC522.h>

#define SS_PIN 10
#define RST_PIN 9
#define LED_VERDE 2
#define LED_ROSSO 3

MFRC522 rfid(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;

// TAG AUTORIZZATO
String tagAutorizzato = "36 F1 38 DA";

void setup() {
  Serial.begin(9600);
  SPI.begin();
  rfid.PCD_Init();
  
  pinMode(LED_VERDE, OUTPUT);
  pinMode(LED_ROSSO, OUTPUT);
  
  // Chiave di default
  for (byte i = 0; i < 6; i++) {
    key.keyByte[i] = 0xFF;
  }
  
  Serial.println("SISTEMA RFID PRONTO");
  Serial.println("Comandi: L=Leggi  S=Scrivi  I=Info");
  Serial.println();
}

void loop() {
  if (Serial.available() > 0) {
    char comando = Serial.read();
    
    if (comando == 'L' || comando == 'l') {
      leggiDati();
      resettaLettore();
    }
    else if (comando == 'S' || comando == 's') {
      scriviDati();
      resettaLettore();
    }
    else if (comando == 'I' || comando == 'i') {
      mostraInfo();
      resettaLettore();
    }
  }
  delay(100);
}

void mostraInfo() {
  Serial.println("\n>> Avvicina la tessera...");
  
  if (!aspettaTessera()) {
    Serial.println("TIMEOUT - Nessuna tessera rilevata");
    return;
  }
  
  // Legge e formatta l'UID
  String uidLetto = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) uidLetto += "0";
    uidLetto += String(rfid.uid.uidByte[i], HEX);
    if (i < rfid.uid.size - 1) uidLetto += " ";
  }
  uidLetto.toUpperCase();
  
  Serial.print("UID: ");
  Serial.println(uidLetto);
  
  // Controllo accesso
  if (uidLetto == tagAutorizzato) {
    Serial.println("ACCESSO CONFERMATO!");
    digitalWrite(LED_VERDE, HIGH);
    delay(2000);
    digitalWrite(LED_VERDE, LOW);
  } else {
    Serial.println("ACCESSO NEGATO!");
    digitalWrite(LED_ROSSO, HIGH);
    delay(2000);
    digitalWrite(LED_ROSSO, LOW);
  }
  
  terminaSessione();
  Serial.println("Pronto per nuovo comando\n");
}

void leggiDati() {
  Serial.println("\nBlocco da leggere (4-62, escludi 7,11,15,19...):");
  int blocco = aspettaNumero();
  
  if (blocco == -1) {
    Serial.println("TIMEOUT");
    return;
  }
  
  if (!verificaBlocco(blocco)) {
    return;
  }
  
  Serial.println(">> Avvicina la tessera...");
  
  if (!aspettaTessera()) {
    Serial.println("TIMEOUT - Nessuna tessera rilevata");
    return;
  }
  
  if (!autentica(blocco)) {
    terminaSessione();
    return;
  }
  
  byte buffer[18];
  byte dim = sizeof(buffer);
  
  MFRC522::StatusCode status = rfid.MIFARE_Read(blocco, buffer, &dim);
  
  if (status == MFRC522::STATUS_OK) {
    Serial.print("\nBlocco ");
    Serial.print(blocco);
    Serial.print(": ");
    
    for (byte i = 0; i < 16; i++) {
      if (buffer[i] >= 32 && buffer[i] <= 126) {
        Serial.print((char)buffer[i]);
      }
    }
    Serial.println();
    
    digitalWrite(LED_VERDE, HIGH);
    delay(500);
    digitalWrite(LED_VERDE, LOW);
  } else {
    Serial.print("ERRORE lettura: ");
    Serial.println(rfid.GetStatusCodeName(status));
    digitalWrite(LED_ROSSO, HIGH);
    delay(500);
    digitalWrite(LED_ROSSO, LOW);
  }
  
  terminaSessione();
  Serial.println("Pronto per nuovo comando\n");
}

void scriviDati() {
  Serial.println("\nBlocco dove scrivere (4-62, escludi 7,11,15,19...):");
  int blocco = aspettaNumero();
  
  if (blocco == -1) {
    Serial.println("TIMEOUT");
    return;
  }
  
  if (!verificaBlocco(blocco)) {
    return;
  }
  
  Serial.println("Scrivi il testo (max 16 caratteri) e premi INVIO:");
  String testo = aspettaTesto();
  
  if (testo.length() == 0) {
    Serial.println("ERRORE: nessun testo inserito");
    digitalWrite(LED_ROSSO, HIGH);
    delay(500);
    digitalWrite(LED_ROSSO, LOW);
    return;
  }
  
  Serial.println(">> Avvicina la tessera...");
  
  if (!aspettaTessera()) {
    Serial.println("TIMEOUT - Nessuna tessera rilevata");
    return;
  }
  
  if (!autentica(blocco)) {
    terminaSessione();
    return;
  }
  
  byte buffer[16];
  for (byte i = 0; i < 16; i++) {
    buffer[i] = (i < testo.length()) ? testo[i] : 0x00;
  }
  
  MFRC522::StatusCode status = rfid.MIFARE_Write(blocco, buffer, 16);
  
  if (status == MFRC522::STATUS_OK) {
    Serial.print("Salvato: \"");
    Serial.print(testo);
    Serial.println("\"");
    
    digitalWrite(LED_VERDE, HIGH);
    delay(500);
    digitalWrite(LED_VERDE, LOW);
  } else {
    Serial.print("ERRORE scrittura: ");
    Serial.println(rfid.GetStatusCodeName(status));
    digitalWrite(LED_ROSSO, HIGH);
    delay(500);
    digitalWrite(LED_ROSSO, LOW);
  }
  
  terminaSessione();
  Serial.println("Pronto per nuovo comando\n");
}

// ============= FUNZIONI DI SUPPORTO =============

bool aspettaTessera() {
  unsigned long timeout = millis();
  
  // Prima aspetta che NON ci sia nessuna tessera
  while (millis() - timeout < 2000) {
    if (!rfid.PICC_IsNewCardPresent()) {
      break;
    }
    rfid.PICC_HaltA();
    delay(100);
  }
  
  // Ora aspetta una NUOVA tessera
  timeout = millis();
  while (millis() - timeout < 10000) {
    if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
      Serial.println("Tessera rilevata!");
      return true;
    }
    delay(100);
  }
  return false;
}

int aspettaNumero() {
  while (Serial.available() > 0) Serial.read();
  
  unsigned long timeout = millis();
  while (millis() - timeout < 60000) {
    if (Serial.available() > 0) {
      int num = Serial.parseInt();
      while (Serial.available() > 0) Serial.read();
      Serial.println(num);
      return num;
    }
  }
  return -1;
}

String aspettaTesto() {
  while (Serial.available() > 0) Serial.read();
  
  String testo = "";
  unsigned long timeout = millis();
  
  while (millis() - timeout < 60000) {
    if (Serial.available() > 0) {
      char c = Serial.read();
      if (c == '\n' || c == '\r') {
        if (testo.length() > 0) break;
      } else if (testo.length() < 16) {
        testo += c;
        Serial.print(c);
      }
      timeout = millis();
    }
  }
  
  Serial.println();
  return testo;
}

bool verificaBlocco(int blocco) {
  if (blocco < 4 || blocco > 62 || blocco % 4 == 3) {
    Serial.println("ERRORE: Blocco non valido!");
    Serial.println("Usa: 4,5,6,8,9,10,12,13,14...");
    digitalWrite(LED_ROSSO, HIGH);
    delay(500);
    digitalWrite(LED_ROSSO, LOW);
    return false;
  }
  return true;
}

bool autentica(int blocco) {
  byte settore = blocco / 4;
  byte bloccoTrailer = settore * 4 + 3;
  
  MFRC522::StatusCode status = rfid.PCD_Authenticate(
    MFRC522::PICC_CMD_MF_AUTH_KEY_A,
    bloccoTrailer,
    &key,
    &(rfid.uid)
  );
  
  if (status != MFRC522::STATUS_OK) {
    Serial.print("ERRORE Autenticazione: ");
    Serial.println(rfid.GetStatusCodeName(status));
    digitalWrite(LED_ROSSO, HIGH);
    delay(500);
    digitalWrite(LED_ROSSO, LOW);
    return false;
  }
  return true;
}

void terminaSessione() {
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}

void resettaLettore() {
  terminaSessione();
  delay(500);
  rfid.PCD_Init();
}