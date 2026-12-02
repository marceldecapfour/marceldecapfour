# TurtleBot3 Dashboard — ESP32-S3-RLCD-4.2

Projet complet (firmware + pont robot) pour afficher sur l'écran **réflectif 4.2" 400x300
(ST7305, sans rétroéclairage)** de la Waveshare **ESP32-S3-RLCD-4.2** :

- **tension batterie** du TurtleBot3 (et batterie 18650 locale de l'ESP32 via ADC GPIO4),
- **état WiFi** (SSID, IP, RSSI, lien TCP vers le robot),
- **logs du robot** (topic `/rosout`, niveaux inversés pour les erreurs).

Lien **WiFi** : l'ESP32-S3 se connecte en station au réseau WiFi du TurtleBot3 et ouvre
un socket **TCP** vers la Raspberry Pi du robot (port 8888). Aucun câble UART requis.

Affichage : **3 volets plein écran** (**Batterie → WiFi → Logs**), pastilles en bas.
Pas d'écran tactile sur cette carte : on change de volet avec le bouton **KEY**
(appui court = volet suivant, **appui long = commande vocale suivante**).

## Architecture

```
TurtleBot3 (Raspberry Pi, ROS 1 Noetic)
  topics /battery_state, /scan, /rosout
        │  turtlebot3_bridge_node.py (serveur TCP :8888, trames SLIP)
        ▼  WiFi
ESP32-S3-RLCD-4.2 (client TCP)
  LVGL (400x300 monochrome) : 3 volets (Batterie / WiFi / Logs) + barre d'état
```

## 1. Configuration WiFi (obligatoire)

Éditer `include/config.h` :

```cpp
#define WIFI_SSID "TurtleBot3"        // SSID du WiFi du robot (ou de votre box)
#define WIFI_PASS "changeme"          // mot de passe WiFi
#define ROBOT_HOST "192.168.0.10"     // IP de la Raspberry Pi du TurtleBot3
#define ROBOT_TCP_PORT 8888
```

Astuce : sur la Raspberry Pi du TurtleBot3, fixer une IP statique
(`sudo nmcli con mod <connexion> ipv4.addresses 192.168.0.10/24 ...` ou DHCP statique).

## 2. Flasher l'ESP32-S3-RLCD-4.2 (Ubuntu 24.04, USB-C)

```bash
pip install platformio          # ou via l'extension VS Code PlatformIO
cd <ce dossier>
pio run -e esp32-s3-rlcd-42 -t upload   # compile + flash via USB
pio device monitor                     # logs série (115200 bauds)
```

> L'écran RLCD est **réflectif : pas de rétroéclairage**. Éclairez-le (lampe, jour)
> pour voir l'affichage — c'est normal qu'il paraisse noir dans le noir.

## 3. Côté TurtleBot3 (Raspberry Pi, ROS 1 Noetic)

```bash
mkdir -p ~/catkin_ws/src/turtlebot3_bridge/scripts
cp robot/turtlebot3_bridge_node.py ~/catkin_ws/src/turtlebot3_bridge/scripts/
chmod +x ~/catkin_ws/src/turtlebot3_bridge/scripts/turtlebot3_bridge_node.py
cd ~/catkin_ws && catkin_make && source devel/setup.bash
rosrun turtlebot3_bridge turtlebot3_bridge_node.py _port:=8888
# ou en permanence : ajouter au launch de bringup du TurtleBot3
```

## 4. Copier le projet dans PlatformIO Projects

```bash
mkdir -p /home/zukertort/Documents/PlatformIO/Projects/
cp -r <ce dossier> /home/zukertort/Documents/PlatformIO/Projects/TurtleBot3_Dashboard
```

Puis ouvrir dans VS Code : **PlatformIO > Open Folder** →
`/home/zukertort/Documents/PlatformIO/Projects/TurtleBot3_Dashboard`.

## 5. Commande vocale (2 micros ES7210 + haut-parleur ES8311 + MicroSD)

La carte possède 2 micros **ES7210** (I2S DIN=GPIO10) et un codec/ampli **ES8311**
(I2S MCLK=16, BCLK=9, WS=45, DOUT=8 ; I2C @0x18 sur GPIO13/14). L'amplificateur de
haut-parleur est activé par **GPIO46** (géré par le firmware). Vous pouvez
**enregistrer votre propre voix** pour les 4 commandes (11 V, 10,5 V, 9,5 V, 9 V) :
la MicroSD (formatez-la en **FAT32**) est montée sur `/sd` (SDMMC 1 bit :
CLK=GPIO38, CMD=GPIO21, D0=GPIO39).

Dans le moniteur série (`pio device monitor`, 115200 bauds) :

```
rec1   -> enregistre 4 s dans /sd/voice/cmd1.wav  (dites « onze volts »)
rec2   -> /sd/voice/cmd2.wav                      (dites « dix virgule cinq volts »)
rec3   -> /sd/voice/cmd3.wav                      (dites « neuf virgule cinq volts »)
rec4   -> /sd/voice/cmd4.wav                      (dites « neuf volts »)
play1..play4 -> rejoue un fichier
vol 80 -> règle le volume (0-100)
```

- Toutes les **30 s** (`VOICE_PERIOD_S` dans `include/config.h`), l'ESP32 joue la
  commande suivante en cycle : cmd1 → cmd2 → cmd3 → cmd4.
- **Appui long sur le bouton KEY** (GPIO18) : joue immédiatement la commande vocale
  suivante, directement depuis l'interface.
- Les fichiers WAV doivent être en **PCM 16 bits, 16 kHz, stéréo** (c'est ce que
  produit l'enregistrement intégré).

## Protocole (SLIP + CRC8)

Trame : `0xC0 | type(1) | len(2 LE) | data | crc8(1) | 0xC0`, octets `0xC0/0xDB` échappés.

| type | data |
|------|------|
| 0x01 BATT | float32 V, uint8 %, uint8 charge |
| 0x02 SCAN | uint16 n, float32 angle_min, angle_inc, range_min, range_max, n × uint16 mm (0xFFFF = infini) |
| 0x03 LOG  | uint8 niveau rosout, uint16 len, texte |
| 0x04 HB   | uint32 uptime |

## Brochage (Waveshare ESP32-S3-RLCD-4.2)

| Fonction | GPIO |
|---|---|
| LCD ST7305 SPI MOSI/SCLK | 12 / 11 |
| LCD DC / CS / RST | 5 / 40 / 41 |
| I2C SDA/SCL (ES8311 @0x18, ES7210 @0x40, SHTC3 @0x70, PCF85063) | 13 / 14 |
| Audio I2S MCLK/BCLK/WS/DOUT/DIN | 16 / 9 / 45 / 8 / 10 |
| Ampli haut-parleur (enable) | 46 |
| MicroSD (TF) SDMMC 1 bit CLK/CMD/D0 | 38 / 21 / 39 |
| Batterie 18650 (ADC, diviseur x3) | 4 |
| Bouton KEY / BOOT (actif bas) | 18 / 0 |

Écran : ST7305 400x300 **1 bit/pixel**, trame de 15000 octets envoyée en SPI
(10 MHz) après les commandes `0x2A/0x2B/0x2C`. LVGL tourne en 16 bpp (framebuffer
en PSRAM octale 8 Mo) et chaque pixel est seuillé en noir/blanc au flush.
Batterie locale : lue en ADC sur GPIO4 (3,0 V = 0 %, 4,12 V = 100 %).
