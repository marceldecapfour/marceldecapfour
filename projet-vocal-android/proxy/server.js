// Proxy sécurisé Mistral — la clé API ne quitte JAMAIS ce serveur.
// Déployez ce fichier sur un hébergeur (Railway, Render, VPS, etc.)
// avec la variable d'environnement MISTRAL_API_KEY renseignée.
import express from "express";
import multer from "multer";

const app = express();
const upload = multer({ storage: multer.memoryStorage(), limits: { fileSize: 10 * 1024 * 1024 } });
app.use(express.json({ limit: "1mb" }));

const KEY = process.env.MISTRAL_API_KEY;
const API = "https://api.mistral.ai/v1";
const H = { Authorization: "Bearer " + KEY };

if (!KEY) { console.error("MISTRAL_API_KEY manquante"); process.exit(1); }

// 1. Chat texte
app.post("/api/chat", async (req, res) => {
  const r = await fetch(API + "/chat/completions", {
    method: "POST",
    headers: { ...H, "Content-Type": "application/json" },
    body: JSON.stringify({
      model: "mistral-small-latest",
      messages: req.body.messages,
    }),
  });
  res.status(r.status).send(await r.text());
});

// 2. Audio -> texte (Voxtral transcription)
app.post("/api/transcribe", upload.single("audio"), async (req, res) => {
  if (!req.file) return res.status(400).send("fichier audio manquant");
  const form = new FormData();
  form.append("file", new Blob([req.file.buffer]), req.file.originalname || "audio.wav");
  form.append("model", "voxtral-small-latest");
  const r = await fetch(API + "/audio/transcriptions", { method: "POST", headers: H, body: form });
  res.status(r.status).send(await r.text());
});

// 3. Texte -> audio (Voxtral TTS, voix française)
app.post("/api/tts", async (req, res) => {
  const r = await fetch(API + "/audio/speech", {
    method: "POST",
    headers: { ...H, "Content-Type": "application/json" },
    body: JSON.stringify({
      model: "voxtral-small-latest",
      input: String(req.body.text || "").slice(0, 1000),
      voice: "fr-FR",
    }),
  });
  if (!r.ok) return res.status(r.status).send(await r.text());
  res.contentType("audio/mpeg").send(Buffer.from(await r.arrayBuffer()));
});

app.listen(process.env.PORT || 3000, () => console.log("proxy démarré"));
