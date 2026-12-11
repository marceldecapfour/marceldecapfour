# Voice Mistral — Guide pas à pas

App Android de question-réponse vocale avec l'API Mistral (chat + Voxtral).
Rien ne se fait sur la tablette : le développement se fait sur un ordinateur.

## Partie A — Déployer le proxy (à faire une fois, sur un hébergeur)

1. Créez un compte sur un hébergeur gratuit/payant : Railway, Render, ou un petit VPS.
2. Créez un nouveau projet Node.js et copiez-y `proxy/server.js` et `proxy/package.json`.
3. Dans les variables d'environnement du projet, ajoutez : `MISTRAL_API_KEY` = votre clé API créée sur https://console.mistral.ai (section API keys).
4. Déployez. Notez l'URL HTTPS fournie (ex. `https://votre-app.onrender.com`).
5. Testez : `curl https://votre-proxy.example.com/api/chat -H 'Content-Type: application/json' -d '{"messages":[{"role":"user","content":"bonjour"}]}'`

⚠️ Ne mettez JAMAIS la clé API dans l'app Android : elle serait volée.

## Partie B — Ouvrir le projet dans Android Studio (sur PC/Mac/Linux)

1. Téléchargez Android Studio : https://developer.android.com/studio
2. Ouvrez le dossier `projet-vocal-android` : File > Open.
3. Android Studio télécharge Gradle et le SDK automatiquement (premier lancement long).
4. Dans `MainActivity.kt`, remplacez `PROXY` par l'URL HTTPS de votre proxy.
5. Branchez votre tablette en USB, activez le débogage USB (Paramètres > Système > Options de développement > Débogage USB).
6. Cliquez sur ▶️ (Run) en haut : choisissez votre tablette.
7. L'app s'installe et se lance. Autorisez le micro à la première utilisation.

## Partie C — Publier l'app (optionnel)

- Pour un APK partageable : Build > Build Bundle(s)/APK(s) > Build APK(s), puis récupérez le fichier dans `app/build/outputs/apk/`.
- Pour le Play Store : générez un App Bundle signé et suivez la console Play.

## Dépannage

- « Erreur réseau » : vérifiez que PROXY est bien en HTTPS et que le proxy répond (testez avec curl).
- Reconnaissance vocale indisponible : certaines tablettes n'ont pas le service Google Speech. Alternative : enregistrer l'audio et l'envoyer à `POST /api/transcribe` (Voxtral).
- Facturation : l'API est facturée à l'usage (pay-as-you-go), séparément de l'abonnement Pro. Suivez la conso dans https://console.mistral.ai et fixez des limites de dépenses.
