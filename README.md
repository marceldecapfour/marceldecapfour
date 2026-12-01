# TurtleBot3 Dashboard — ESP32-C6-Touch-AMOLED-2.16

Projet complet (firmware + pont robot) pour afficher sur l'écran tactile AMOLED 480x480
Waveshare **ESP32-C6-Touch-AMOLED-2.16** :

- **tension batterie** du TurtleBot3 (et batterie locale de l'ESP32 via AXP2101),
- **captures du lidar** (tracé polaire du topic `/scan`),
- **logs du robot** (topic `/rosout`, niveaux colorés).

Lien **WiFi** : l'ESP32-C6 se connecte en station au réseau WiFi du TurtleBot3 et ouvre
un socket **TCP** vers la Raspberry Pi du robot (port 8888). Aucun câble UART requis.

Affichage : **3 pages plein écran balayables de gauche à droite** (1 balayage = 1 paramètre,
pastilles de page en bas) : **Batterie → LiDAR → Logs**.

## Architecture

```
TurtleBot3 (Raspberry Pi, ROS 1 Noetic)
  topics /battery_state, /scan, /rosout
        │  turtlebot3_bridge_node.py (serveur TCP :8888, trames SLIP)
        ▼  WiFi
ESP32-C6-Touch-AMOLED-2.16 (client TCP)
  LVGL : 3 pages balayables (Batterie / LiDAR / Logs) + barre d'état (lien, batteries)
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

## 2. Flasher l'ESP32 (Ubuntu 24.04, USB-C)

```bash
pip install platformio          # ou via l'extension VS Code PlatformIO
cd <ce dossier>
pio run -t upload               # compile + flash via USB
pio device monitor              # logs série (115200 bauds)
```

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

## 5. Annonce vocale (micro + haut-parleur + MicroSD)

La carte possède 2 micros **ES7210** (I2S DIN=GPIO21) et un codec/ampli **ES8311**
(I2S MCLK=19, BCLK=20, WS=22, DOUT=23 ; I2C @0x18). Vous pouvez **enregistrer votre
propre voix** pour les 4 commandes (11 V, 10,5 V, 9,5 V, 9 V) : la MicroSD 32 Go
(formatez-la en **FAT32**) est montée sur `/sd` (CS=GPIO6, bus SPI partagé avec l'écran).

Dans le moniteur série (`pio device monitor`, 115200 bauds) :

```
rec1   -> enregistre 4 s dans /sd/voice/cmd1.wav  (dites « onze volts »)
rec2   -> /sd/voice/cmd2.wav                      (dites « dix virgule cinq volts »)
rec3   -> /sd/voice/cmd3.wav                      (dites « neuf virgule cinq volts »)
rec4   -> /sd/voice/cmd4.wav                      (dites « neuf volts »)
play1..play4 -> rejoue un fichier
vol 80 -> regle le volume (0-100)
```

Toutes les **30 s** (`VOICE_PERIOD_S` dans `include/config.h`), l'ESP32 joue la
commande suivante en cycle : cmd1 → cmd2 → cmd3 → cmd4 (les 4 tensions de test).
Les fichiers WAV doivent être en **PCM 16 bits, 16 kHz, stéréo** (c'est ce que
produit l'enregistrement intégré).

## Protocole (SLIP + CRC8)

Trame : `0xC0 | type(1) | len(2 LE) | data | crc8(1) | 0xC0`, octets `0xC0/0xDB` échappés.

| type | data |
|------|------|
| 0x01 BATT | float32 V, uint8 %, uint8 charge |
| 0x02 SCAN | uint16 n, float32 angle_min, angle_inc, range_min, range_max, n × uint16 mm (0xFFFF = infini) |
| 0x03 LOG  | uint8 niveau rosout, uint16 len, texte |
| 0x04 HB   | uint32 uptime |

## Brochage (Waveshare ESP32-C6-Touch-AMOLED-2.16)

| Fonction | GPIO |
|---|---|
| LCD CO5300 QSPI SCLK/D0-D3/CS | 0 / 1-4 / 15 |
| I2C SDA/SCL (AXP2101 @0x34, CST9220 @0x5A) | 8 / 7 |
| Tactile RST / INT | 11 / 5 |
| MicroSD (TF) CS | 6 (SPI partagé QSPI) |
| Audio I2S MCLK/BCLK/WS/DOUT/DIN | 19 / 20 / 22 / 23 / 21 |

Alimentation du panneau : ALDO3 de l'AXP2101 (géré par le firmware).
Batterie ESP32 : lue dans l'AXP2101 (reg 0x34/0x35, 1,1 mV/LSB ; % reg 0xA4 ; charge reg 0x01).
