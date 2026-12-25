package com.nexora.cyber3ds;

import android.media.AudioFormat;
import android.media.AudioManager;
import android.media.AudioTrack;

/** Small Android PCM sink used to verify the native-to-AudioTrack path. */
final class AndroidPcmAudioOutput {
    interface Source {
        boolean startTestTone();
        int read(short[] destination);
    }

    private static final int SAMPLE_RATE = 44100;
    private static final int CHUNK_SAMPLES = 512;
    private final Source source;
    private AudioTrack track;
    private Thread worker;
    private volatile boolean running;

    AndroidPcmAudioOutput(Source source) {
        this.source = source;
    }

    synchronized boolean startTestTone() {
        if (running || !source.startTestTone()) return false;
        int minimum = AudioTrack.getMinBufferSize(SAMPLE_RATE,
                AudioFormat.CHANNEL_OUT_MONO, AudioFormat.ENCODING_PCM_16BIT);
        if (minimum <= 0) return false;
        track = new AudioTrack(AudioManager.STREAM_MUSIC, SAMPLE_RATE,
                AudioFormat.CHANNEL_OUT_MONO, AudioFormat.ENCODING_PCM_16BIT,
                Math.max(minimum, CHUNK_SAMPLES * 4), AudioTrack.MODE_STREAM);
        if (track.getState() != AudioTrack.STATE_INITIALIZED) {
            track.release();
            track = null;
            return false;
        }
        running = true;
        track.play();
        worker = new Thread(this::pump, "CYBER3DS-AudioTrack");
        worker.start();
        return true;
    }

    private void pump() {
        short[] buffer = new short[CHUNK_SAMPLES];
        try {
            while (running) {
                int count = source.read(buffer);
                if (count <= 0) break;
                int offset = 0;
                while (running && offset < count) {
                    int written = track.write(buffer, offset, count - offset);
                    if (written <= 0) return;
                    offset += written;
                }
                if (count < buffer.length) break;
            }
        } finally {
            synchronized (this) {
                running = false;
                if (track != null) {
                    try { track.stop(); } catch (IllegalStateException ignored) { }
                    track.release();
                    track = null;
                }
                worker = null;
            }
        }
    }

    synchronized void stop() {
        running = false;
        if (track != null) {
            try { track.pause(); track.flush(); track.stop(); }
            catch (IllegalStateException ignored) { }
            track.release();
            track = null;
        }
        worker = null;
    }
}
