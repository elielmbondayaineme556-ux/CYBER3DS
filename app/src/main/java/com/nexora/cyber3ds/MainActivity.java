package com.nexora.cyber3ds;

import android.app.Activity;
import android.app.ActivityManager;
import android.content.pm.FeatureInfo;
import android.os.Build;
import android.os.Bundle;
import android.os.Debug;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

import android.opengl.GLSurfaceView;

public class MainActivity extends Activity {
    private final ExecutorService diagnosticsExecutor = Executors.newSingleThreadExecutor();
    private final Handler mainHandler = new Handler(Looper.getMainLooper());
    private static final boolean NATIVE_LIBRARY_LOADED;
    static {
        boolean loaded;
        try {
            System.loadLibrary("cyber3ds_core");
            loaded = true;
        } catch (UnsatisfiedLinkError error) {
            loaded = false;
        }
        NATIVE_LIBRARY_LOADED = loaded;
    }

    private native String nativeGetEngineVersion();
    private native String nativeGetCoreStatus();
    private native String nativeGetMemoryStatus();

    private TextView deviceInfo;
    private TextView graphicsInfo;
    private TextView statusInfo;
    private TextView feasibilityInfo;
    private Button gpuTestButton;
    private boolean gpuTestStarted = false;
    private LinearLayout content;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(24, 28, 24, 24);

        TextView title = new TextView(this);
        title.setText("CYBER3DS 0.19.0-dev");
        title.setTextSize(26);
        title.setGravity(Gravity.CENTER);
        content.addView(title);

        TextView subtitle = new TextView(this);
        subtitle.setText("Diagnostic matériel avancé — aucune émulation de jeu pour le moment.");
        subtitle.setTextSize(14);
        subtitle.setPadding(0, 12, 0, 20);
        content.addView(subtitle);

        deviceInfo = new TextView(this);
        deviceInfo.setTextSize(14);
        content.addView(deviceInfo);

        feasibilityInfo = new TextView(this);
        feasibilityInfo.setTextSize(14);
        feasibilityInfo.setPadding(0, 18, 0, 12);
        content.addView(feasibilityInfo);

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
        content.addView(statusInfo);

        graphicsInfo = new TextView(this);
        graphicsInfo.setText("Test GPU non lancé. Il peut être démarré à la demande.");
        graphicsInfo.setTextSize(14);
        graphicsInfo.setPadding(0, 18, 0, 0);
        content.addView(graphicsInfo);

        gpuTestButton = new Button(this);
        gpuTestButton.setText("Tester le GPU");
        gpuTestButton.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View view) {
                startGpuTest();
            }
        });
        content.addView(gpuTestButton);

        ScrollView scroll = new ScrollView(this);
        scroll.addView(content);
        setContentView(scroll);

        statusInfo.setText("Prêt. Les diagnostics seront chargés après l’affichage de cet écran.");
        content.post(new Runnable() {
            @Override
            public void run() {
                refreshDiagnostics();
            }
        });
    }

    private void startGpuTest() {
        if (gpuTestStarted) return;
        gpuTestStarted = true;
        gpuTestButton.setEnabled(false);
        gpuTestButton.setText("Test GPU en cours…");
        graphicsInfo.setText("Initialisation du test graphique…");

        GLSurfaceView glView = new GLSurfaceView(this);
        glView.setEGLContextClientVersion(2);
        glView.setRenderer(new GLSurfaceView.Renderer() {
            @Override
            public void onSurfaceCreated(GL10 gl, EGLConfig config) {
                final String version = gl.glGetString(GL10.GL_VERSION);
                final String renderer = gl.glGetString(GL10.GL_RENDERER);
                runOnUiThread(new Runnable() {
                    @Override
                    public void run() {
                        graphicsInfo.setText(
                                "OpenGL ES : " + version + "\nGPU renderer : " + renderer);
                        gpuTestButton.setText("Test GPU terminé");
                        gpuTestButton.setEnabled(true);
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
        statusInfo.setText("Diagnostic en cours…");
        diagnosticsExecutor.execute(new Runnable() {
            @Override
            public void run() {
                final String deviceReport = buildDeviceReport();
                final String feasibilityReport = buildFeasibilityReport();
                final String nativeReport = "Diagnostic actualisé avec les données actuelles du téléphone.\\n"
                        + "Noyau natif : " + getNativeEngineVersion() + "\\n"
                        + "État : " + getNativeCoreStatus() + "\\n"
                        + "Mémoire native : " + getNativeMemoryStatus();
                mainHandler.post(new Runnable() {
                    @Override
                    public void run() {
                        if (isFinishing() || (Build.VERSION.SDK_INT >= 17 && isDestroyed())) return;
                        deviceInfo.setText(deviceReport);
                        feasibilityInfo.setText(feasibilityReport);
                        statusInfo.setText(nativeReport);
                    }
                });
            }
        });
    }

    @Override
    protected void onDestroy() {
        diagnosticsExecutor.shutdownNow();
        super.onDestroy();
    }

    private String getNativeEngineVersion() {
        if (!NATIVE_LIBRARY_LOADED) {
            return "indisponible (bibliothèque native non chargée)";
        }
        try { return nativeGetEngineVersion(); }
        catch (UnsatisfiedLinkError error) {
            return "indisponible (fonction native absente)";
        }
    }

    private String getNativeCoreStatus() {
        if (!NATIVE_LIBRARY_LOADED) {
            return "indisponible (bibliothèque native non chargée)";
        }
        try { return nativeGetCoreStatus(); }
        catch (UnsatisfiedLinkError error) {
            return "indisponible (fonction native absente)";
        }
    }

    private String getNativeMemoryStatus() {
        if (!NATIVE_LIBRARY_LOADED) {
            return "indisponible (bibliothèque native non chargée)";
        }
        try { return nativeGetMemoryStatus(); }
        catch (UnsatisfiedLinkError error) {
            return "indisponible (fonction native absente)";
        }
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

        report.append("\nCœurs CPU visibles : ")
                .append(Runtime.getRuntime().availableProcessors());

        ActivityManager activityManager =
                (ActivityManager) getSystemService(ACTIVITY_SERVICE);
        ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
        if (activityManager != null) {
            activityManager.getMemoryInfo(memory);
            report.append(String.format(Locale.US, "\nRAM totale : %.0f Mo",
                    memory.totalMem / (1024.0 * 1024.0)));
            report.append(String.format(Locale.US, "\nRAM disponible : %.0f Mo",
                    memory.availMem / (1024.0 * 1024.0)));
            report.append("\nAppareil déclaré à faible RAM : ")
                    .append(activityManager.isLowRamDevice() ? "oui" : "non");
        } else {
            report.append("\nInformations RAM indisponibles.");
        }

        report.append(String.format(Locale.US, "\nMémoire utilisée par l'app : %.1f Mo",
                Debug.getPss() / 1024.0));

        report.append("\nFonctionnalités Vulkan déclarées : ")
                .append(getVulkanFeatureReport());
        return report.toString();
    }

    private String buildFeasibilityReport() {
        StringBuilder report = new StringBuilder();
        report.append("ÉVALUATION PRÉLIMINAIRE 3DS\n");

        boolean supports64Bit = false;
        if (Build.VERSION.SDK_INT >= 21) {
            for (String abi : Build.SUPPORTED_ABIS) {
                if (abi.contains("64")) {
                    supports64Bit = true;
                    break;
                }
            }
        }

        ActivityManager manager =
                (ActivityManager) getSystemService(ACTIVITY_SERVICE);
        ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
        long totalRam = 0;
        if (manager != null) {
            manager.getMemoryInfo(memory);
            totalRam = memory.totalMem;
        }

        if (!supports64Bit) {
            report.append("Architecture détectée : 32 bits.\n");
            report.append("Avertissement : les moteurs Android qui exigent 64 bits ne sont pas compatibles avec cette configuration.\n");
        } else {
            report.append("Architecture 64 bits détectée. Cela ne garantit pas la compatibilité d'un émulateur.\n");
        }

        if (totalRam > 0) {
            report.append(String.format(Locale.US, "RAM totale détectée : %.1f Go.\n",
                    totalRam / (1024.0 * 1024.0 * 1024.0)));
            if (totalRam < 4L * 1024L * 1024L * 1024L) {
                report.append("Marge mémoire potentiellement limitée pour l'émulation 3DS.\n");
            }
        } else {
            report.append("Mémoire totale : information indisponible.\n");
        }

        report.append("Conclusion : compatibilité 3DS non démontrée. Ce diagnostic ne lance aucun jeu et ne mesure pas les performances d'un moteur.");
        return report.toString();
    }

    private String getVulkanFeatureReport() {
        try {
            FeatureInfo[] features = getPackageManager().getSystemAvailableFeatures();
            StringBuilder vulkan = new StringBuilder();
            for (FeatureInfo feature : features) {
                if (feature.name != null && feature.name.startsWith("android.hardware.vulkan")) {
                    if (vulkan.length() > 0) vulkan.append(", ");
                    vulkan.append(feature.name);
                    if (feature.version > 0) vulkan.append(" (version ")
                            .append(feature.version).append(")");
                }
            }
            if (vulkan.length() == 0) {
                return "aucune annoncée par Android (à confirmer par un test natif)";
            }
            return vulkan.toString();
        } catch (RuntimeException exception) {
            return "lecture indisponible";
        }
    }
}
