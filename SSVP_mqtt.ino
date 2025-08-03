#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <time.h>
#include <TZ.h>
#include <FS.h>
#include <LittleFS.h>
#include <CertStoreBearSSL.h>
//#include <RH_ASK.h>
//#include <SPI.h>

#define MSG_BUFFER_SIZE (500)

const char* ssid = "Telekom-674998";
const char* password = "6348238465858756";
//const char* ssid = "SA-TA-NA-MA1";
//const char* password = "0B44F2ECF4";
const char* mqtt_server = "afea91c84723439496736c4e5b98bac3.s1.eu.hivemq.cloud";

//RH_ASK driver;
//static const uint8_t fmReveiving   = 4;

BearSSL::CertStore certStore;
WiFiClientSecure espClient;
PubSubClient * client;

unsigned long lastMsg = 0;
char msg[MSG_BUFFER_SIZE];
//char RFmsg[MSG_BUFFER_SIZE];
int pir = 5;
int vib = 16;
int snd = A0;
int tmp_snd;
int tmp_pir;
int tmp_vib;

void setup_wifi() {
  delay(10);
  // We start by connecting to a WiFi network
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  randomSeed(micros());

  Serial.println("");
  Serial.println("WiFi connected");
  Serial.println("IP address: ");
  Serial.println(WiFi.localIP());
}


void setDateTime() {
  configTime(TZ_Europe_Berlin, "pool.ntp.org", "time.nist.gov");

  Serial.print("Waiting for NTP time sync: ");
  time_t now = time(nullptr);
  while (now < 8 * 3600 * 2) {
    delay(100);
    Serial.print(".");
    now = time(nullptr);
  }
  Serial.println();

  struct tm timeinfo;
  gmtime_r(&now, &timeinfo);
  Serial.printf("%s %s", tzname[0], asctime(&timeinfo));
}


void callback(char* topic, byte* payload, unsigned int length) {
  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("] ");
  for (int i = 0; i < length; i++) {
    Serial.print((char)payload[i]);
  }
  Serial.println();

  // Switch on the LED if the first character is present
  if ((char)payload[0] != NULL) {
    digitalWrite(LED_BUILTIN, LOW); // Turn the LED on (Note that LOW is the voltage level
    // but actually the LED is on; this is because
    // it is active low on the ESP-01)
    delay(500);
    digitalWrite(LED_BUILTIN, HIGH); // Turn the LED off by making the voltage HIGH
  } else {
    digitalWrite(LED_BUILTIN, HIGH); // Turn the LED off by making the voltage HIGH
  }
}


void reconnect() {
  // Loop until we’re reconnected
  while (!client->connected()) {
    Serial.print("Attempting MQTT connection…");
    String clientId = "ESP8266Client - MyClient";
    // Attempt to connect
    // Insert your password
    if (client->connect(clientId.c_str(), "admin", "Admin123")) {
      Serial.println("connected");
      // Once connected, publish an announcement…
      client->publish("testTopic", "hello world");
      // … and resubscribe
      client->subscribe("testTopic");
    } else {
      Serial.print("failed, rc = ");
      Serial.print(client->state());
      Serial.println(" try again in 5 seconds");
      // Wait 5 seconds before retrying
      delay(5000);
    }
  }
}


void setup() {

  pinMode(5, INPUT); // pir szenzor 
  pinMode(16, INPUT); // vibro szenzor 
  pinMode(A0, INPUT); // snoud szenzor
  tmp_pir = 0;
  tmp_vib = 0;
  tmp_snd = 0;

 // if (!driver.init())
  //   Serial.println("init failed");
  
  delay(500);
  // When opening the Serial Monitor, select 9600 Baud
  Serial.begin(9600);
  delay(500);

  LittleFS.begin();
  setup_wifi();
  setDateTime();

  pinMode(LED_BUILTIN, OUTPUT); // Initialize the LED_BUILTIN pin as an output

  // you can use the insecure mode, when you want to avoid the certificates
  //espclient->setInsecure();

  int numCerts = certStore.initCertStore(LittleFS, PSTR("/certs.idx"), PSTR("/certs.ar"));
  Serial.printf("Number of CA certs read: %d\n", numCerts);
  if (numCerts == 0) {
    Serial.printf("No certs found. Did you run certs-from-mozilla.py and upload the LittleFS directory before running?\n");
    return; // Can't connect to anything w/o certs!
  }

  BearSSL::WiFiClientSecure *bear = new BearSSL::WiFiClientSecure();
  // Integrate the cert store with this connection
  bear->setCertStore(&certStore);

  client = new PubSubClient(*bear);

  client->setServer(mqtt_server, 8883);
  client->setCallback(callback);
}

void loop() {

  PirSens();
  VibroSens();
  SoundSens();
  //RFreceiver();
  
  if (!client->connected()) {
    reconnect();
  }
  client->loop();

  unsigned long now = millis();
  if (now - lastMsg > 2000) {
    lastMsg = now;
    snprintf (msg, MSG_BUFFER_SIZE, "Pir s.: %d, Vibro s.: %d, Sound s.: %d, RF-Üzenet:", tmp_pir, tmp_vib, tmp_snd  );
    tmp_pir = 0;
    tmp_vib = 0;
    tmp_snd = 0;
    Serial.print("Publish message: ");
    Serial.println(msg);
    client->publish("testTopic", msg);
  }
}

void SoundSens()
{
  int anahang = analogRead(snd);
  if (anahang > 350  && tmp_snd < 5)
  {
    tmp_snd = 5;
  }
  else if (anahang > 300  && tmp_snd < 4)
  {
    tmp_snd = 4;
  }
  else if (anahang > 100  && tmp_snd < 3)
  {
    tmp_snd = 3;
  }
  else if (anahang > 30  && tmp_snd < 2)
  {
    tmp_snd = 2;
  }
  else if (anahang > 20  && tmp_snd < 1)
  {
    tmp_snd = 1;
  }
}

void PirSens()
{
  if (tmp_pir == 0 && digitalRead(pir))
  {
    tmp_pir = 1;
  }
}

void VibroSens()
{
  if ( tmp_vib == 0 && !digitalRead(vib))
  {
    tmp_vib = 1;
  }
}

/*void RFreceiver()
{
      uint8_t buf[RH_ASK_MAX_MESSAGE_LEN];
    uint8_t buflen = sizeof(buf);

    if (driver.recv(buf, &buflen)) // Non-blocking
    {
  int i;

  // Message with a good checksum received, dump it.
  driver.printBuffer("Got:", buf, buflen);
  sprintf(RFmsg, "%s", buf);
  if (myTranzmitterSwitch.available()) 
  {
    sprintf(RFmsg, "%u", myTranzmitterSwitch.getReceivedValue());
    Serial.println("RF üzenet:");
    Serial.println(RFmsg);
    myTranzmitterSwitch.resetAvailable();
  }
}*/
