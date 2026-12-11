package com.example.voicemistral

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Bundle
import android.speech.RecognizerIntent
import android.view.LayoutInflater
import android.view.View
import android.view.ViewGroup
import android.widget.Button
import android.widget.EditText
import android.widget.TextView
import android.widget.Toast
import androidx.appcompat.app.AppCompatActivity
import androidx.core.app.ActivityCompat
import androidx.recyclerview.widget.LinearLayoutManager
import androidx.recyclerview.widget.RecyclerView
import okhttp3.Call
import okhttp3.Callback
import okhttp3.MediaType.Companion.toMediaType
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.RequestBody.Companion.toRequestBody
import okhttp3.Response
import org.json.JSONObject
import java.io.IOException

class MainActivity : AppCompatActivity() {

    private lateinit var recycler: RecyclerView
    private lateinit var input: EditText
    private val adapter = ChatAdapter()
    private val client = OkHttpClient()

    // ⚠️ Mettez ici l'URL HTTPS de VOTRE proxy (jamais la clé API dans l'app)
    private val PROXY = "https://votre-proxy.example.com"

    private var tts: android.speech.tts.TextToSpeech? = null

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        recycler = findViewById(R.id.recycler)
        input = findViewById(R.id.input)
        recycler.layoutManager = LinearLayoutManager(this)
        recycler.adapter = adapter

        tts = android.speech.tts.TextToSpeech(this) { status ->
            if (status == android.speech.tts.TextToSpeech.SUCCESS) {
                tts?.language = java.util.Locale.FRENCH
            }
        }

        findViewById<Button>(R.id.btnSend).setOnClickListener {
            val q = input.text.toString().trim()
            if (q.isNotEmpty()) { input.text.clear(); sendText(q) }
        }
        findViewById<Button>(R.id.btnMic).setOnClickListener { startVoiceInput() }
    }

    private fun startVoiceInput() {
        if (ActivityCompat.checkSelfPermission(this, Manifest.permission.RECORD_AUDIO)
            != PackageManager.PERMISSION_GRANTED) {
            ActivityCompat.requestPermissions(this, arrayOf(Manifest.permission.RECORD_AUDIO), 1)
            return
        }
        val intent = Intent(RecognizerIntent.ACTION_RECOGNIZE_SPEECH).apply {
            putExtra(RecognizerIntent.EXTRA_LANGUAGE_MODEL,
                RecognizerIntent.LANGUAGE_MODEL_FREE_FORM)
            putExtra(RecognizerIntent.EXTRA_LANGUAGE, "fr-FR")
            putExtra(RecognizerIntent.EXTRA_PROMPT, "Parlez…")
        }
        try { startActivityForResult(intent, REQ_VOICE) }
        catch (e: Exception) { Toast.makeText(this, "Reconnaissance vocale indisponible", Toast.LENGTH_SHORT).show() }
    }

    @Deprecated("Deprecated in Java")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode == REQ_VOICE && resultCode == RESULT_OK) {
            val texte = data?.getStringArrayListExtra(RecognizerIntent.EXTRA_RESULTS)?.firstOrNull()
            if (!texte.isNullOrEmpty()) sendText(texte)
        }
    }

    private fun sendText(question: String) {
        addMessage(question, isUser = true)
        addMessage("…", isUser = false)

        val payload = JSONObject().put("messages", org.json.JSONArray()
            .put(JSONObject().put("role", "user").put("content", question)))
        val req = Request.Builder()
            .url(PROXY + "/api/chat")
            .post(payload.toString().toRequestBody("application/json".toMediaType()))
            .build()

        client.newCall(req).enqueue(object : Callback {
            override fun onResponse(call: Call, response: Response) {
                val body = response.body?.string().orEmpty()
                val reponse = try {
                    JSONObject(body).getJSONArray("choices")
                        .getJSONObject(0).getJSONObject("message").getString("content")
                } catch (e: Exception) { "Erreur : " + body }
                runOnUiThread {
                    adapter.items.removeAt(adapter.items.size - 1)
                    addMessage(reponse, isUser = false)
                    speak(reponse)
                }
            }
            override fun onFailure(call: Call, e: IOException) {
                runOnUiThread {
                    adapter.items.removeAt(adapter.items.size - 1)
                    addMessage("Erreur réseau : " + e.message, isUser = false)
                }
            }
        })
    }

    private fun speak(texte: String) {
        tts?.speak(texte.take(400), android.speech.tts.TextToSpeech.QUEUE_FLUSH, null, "rep1")
    }

    private fun addMessage(texte: String, isUser: Boolean) {
        adapter.items.add(texte to isUser)
        adapter.notifyItemInserted(adapter.items.size - 1)
        recycler.scrollToPosition(adapter.items.size - 1)
    }

    override fun onDestroy() { tts?.shutdown(); super.onDestroy() }

    companion object { private const val REQ_VOICE = 42 }
}

class ChatAdapter : RecyclerView.Adapter<ChatAdapter.VH>() {
    val items = mutableListOf<Pair<String, Boolean>>()
    class VH(v: View) : RecyclerView.ViewHolder(v)
    override fun onCreateViewHolder(parent: ViewGroup, viewType: Int) =
        VH(LayoutInflater.from(parent.context).inflate(R.layout.item_msg, parent, false))
    override fun onBindViewHolder(holder: VH, position: Int) {
        val (texte, isUser) = items[position]
        holder.itemView.findViewById<TextView>(R.id.msg).apply {
            text = texte
            setBackgroundColor(if (isUser) 0xFFE3F2FD.toInt() else 0xFFF5F5F5.toInt())
        }
    }
    override fun getItemCount() = items.size
}
