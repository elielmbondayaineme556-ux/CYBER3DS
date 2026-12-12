package com.nexora.cyber3ds;

import android.app.Activity;
import android.app.ActivityManager;
import android.opengl.GLSurfaceView;
import android.os.Build;
import android.os.Bundle;
import android.os.Debug;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.util.Locale;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public class MainActivity extends Activity {
    private TextView deviceInfo;
    private TextView graphicsInfo;
    private TextView statusInfo;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(24, 28, 24, 24);

        TextView title = new TextView(this);
        title.setText("CYBER3DS 0.2.0");
        title.setTextSize(26);
        title.setGravity(Gravity.CENTER);
        content.addView(title);

        TextView subtitle = new TextView(this);
        subtitle.setText("Diagnostic Android interactif — aucune émulation de jeu pour le moment.");
        subtitle.setTextSize(14);
        subtitle.setPadding(0, 12, 0, 20);
        content.addView(subtitle);

        deviceInfo = new TextView(this);
        deviceInfo.setTextSize(14);
        content.addView(deviceInfo);

        Button refreshButton = new Button(this);
        refreshButton.setText("Actualiser le diagnostic");
        refreshButton.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View view) {
                refreshDiagnostics();
            }
        });
        content.addView(refreshButton);

        statusInfo = new TextView(this);
        statusInfo.setTextSize(13);
        statusInfo.setPadding(0, 8, 0, 8);
        statusInfo.setText("Diagnostic prêt.");
        content.addView(statusInfo);

        graphicsInfo = new TextView(this);
        graphicsInfo.setText("OpenGL : initialisation…");
        graphicsInfo.setTextSize(14);
        graphicsInfo.setPadding(0, 18, 0, 0);
        content.addView(graphicsInfo);

        ScrollView scroll = new ScrollView(this);
        scroll.addView(content);
        setContentView(scroll);

        refreshDiagnostics();

        GLSurfaceView glView = new GLSurfaceView(this);
        glView.setEGLContextClientVersion(2);
        glView.setRenderer(new GLSurfaceView.Renderer() {
            @Override public void onSurfaceCreated(GL10 gl, EGLConfig config) {
                final String version = gl.glGetString(GL10.GL_VERSION);
                final String renderer = gl.glGetString(GL10.GL_RENDERER);
                runOnUiThread(new Runnable() {
                    @Override
                    public void run() {
                        graphicsInfo.setText(
                                "OpenGL ES : " + version + "\nGPU renderer : " + renderer);
                    }
                });
            }
            @Override public void onSurfaceChanged(GL10 gl, int width, int height) { }
            @Override public void onDrawFrame(GL10 gl) { }
        });
        glView.setLayoutParams(new LinearLayout.LayoutParams(1, 1));
        glView.setAlpha(0f);
        content.addView(glView);
    }

    private void refreshDiagnostics() {
        deviceInfo.setText(buildDeviceReport());
        statusInfo.setText("Diagnostic actualisé avec les données actuelles du téléphone.");
    }

    private String buildDeviceReport() {
        StringBuilder report = new StringBuilder();
        report.append("Appareil : ").append(Build.MANUFACTURER).append(" ")
                .append(Build.MODEL).append("\n");
        report.append("Android : ").append(Build.VERSION.RELEASE)
                .append(" (API ").append(Build.VERSION.SDK_INT).append(")\n");
        report.append("ABI : ");
        if (Build.VERSION.SDK_INT >= 21) {
            for (String abi : Build.SUPPORTED_ABIS) report.append(abi).append(" ");
        } else {
            report.append(Build.CPU_ABI);
        }

        ActivityManager activityManager =
                (ActivityManager) getSystemService(ACTIVITY_SERVICE);
        ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
        if (activityManager != null) {
            activityManager.getMemoryInfo(memory);
            report.append(String.format(Locale.US, "\nRAM totale : %.0f Mo",
                    memory.totalMem / (1024.0 * 1024.0)));
            report.append(String.format(Locale.US, "\nRAM disponible : %.0f Mo",
                    memory.availMem / (1024.0 * 1024.0)));
        } else {
            report.append("\nInformations RAM indisponibles.");
        }

        report.append(String.format(Locale.US, "\nMémoire utilisée par l'app : %.1f Mo",
                Debug.getPss() / 1024.0));
        return report.toString();
    }
}
