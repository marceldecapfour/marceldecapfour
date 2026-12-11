# Conversation — Assistant vocal sur LILYGO T-Embed CC1101 Plus (ESP32-S3)

## Question de l'utilisateur

LILYGO T-Embed CC1101 Plus ESP32-S3, avec ce matériel je voudrais (pour une personne mal voyante) utiliser la commande vocale de chez soi avec le wifi pour poser des questions sur internet ou (sur mistral IA) et avoir la réponse en vocale sur l'appareil, est-ce possible ?

## Réponse

Oui, c'est techniquement possible avec cette carte — c'est même un bon choix pour ce cas d'usage.

### Ce que la carte offre

La **T-Embed CC1101 Plus** (ESP32-S3, 16 Mo flash / 8 Mo PSRAM) intègre tout ce qu'il faut :
- **Wi-Fi** pour communiquer avec Internet
- **Microphone** + **haut-parleur** (via un ampli I2S de type MAX98357A) : entrée et sortie vocale embarquées
- Un écran TFT, un encodeur rotatif et un bouton — utiles pour une personne malvoyante (l'écran peut être complété par des confirmations vocales)

### Architecture possible

Pipeline vocal complet :

1. **Détection du mot d'éveil** sur l'ESP32-S3 (ex. WakeNet d'Espressif, fonctionne en local grâce aux 8 Mo de PSRAM) — ou simplement le bouton BOOT.
2. **Enregistrement de la question** via le micro, envoi en Wi-Fi à un service de **speech-to-text** (Whisper API d'OpenAI, Google Speech, ou Whisper en local sur un petit serveur maison).
3. **Traitement de la question** : appel à l'**API Mistral** (`chat/completions`) pour le raisonnement, éventuellement couplé à une **recherche web** (API Brave/Tavily/DuckDuckGo) si la question exige des infos à jour — Mistral seul répond avec ses connaissances d'entraînement.
4. **Réponse vocale** : le texte est converti en audio par un service de **text-to-speech** (ElevenLabs, Google TTS, ou Piper en local), puis le MP3 est streamé sur le haut-parleur via Wi-Fi.

Point important : **Mistral ne fournit ni STT ni TTS** — son API ne fait que du texte (chat + vision). Il faut donc l'associer à un service de reconnaissance vocale et un de synthèse vocale.

### Deux variantes

- **100 % cloud** (le plus simple à développer) : ESP32-S3 → Wi-Fi → APIs cloud (Whisper + Mistral + TTS). Latence de 2–5 s, mais nécessite des clés API et une connexion Internet.
- **Hybride/local** (meilleur pour la vie privée et une personne malvoyante) : l'ESP32 envoie l'audio à un petit serveur à la maison (Raspberry Pi avec Whisper local + Piper + moteur de recherche local), et ne parle à Mistral que pour les questions générales. Le CC1101 de la carte peut même servir de lien radio local avec ce serveur.

### Limites à connaître

- Le haut-parleur intégré est petit : voix compréhensible, mais qualité « gadget », pas Hi-Fi. Un petit haut-parleur externe sur la sortie de l'ampli améliore nettement le confort.
- Le micro intégré fonctionne pour la voix proche (30–50 cm), moins bien en ambiance bruyante.
- Budget API à prévoir en cloud (STT + TTS facturés à l'usage).

### Conclusion

Oui, faisable tel quel avec ce matériel, soit en 100 % cloud, soit avec un petit relais local à la maison — la seconde option est généralement la plus adaptée et la plus fiable pour un usage quotidien par une personne malvoyante.

## Demande de l'utilisateur

Merci, peux tu sauvegarder cette conversation
