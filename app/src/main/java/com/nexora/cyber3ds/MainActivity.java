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
import android.view.KeyEvent;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.util.Locale;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.IOException;
import android.content.Intent;
import android.net.Uri;
import android.database.Cursor;
import android.provider.OpenableColumns;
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

    private native int[] nativePreview(int screen);
    private native int[] nativeDualScreenPreview();
    private native int[] nativePrototypeFrame();
    private native void nativeUpdateTouch(int x, int y, boolean pressed);
    private native String nativeGetTouchStatus();
    private native void nativeUpdateButtons(int mask);
    private native String nativeGetInputStatus();
    private native String nativeGetInputSnapshot();
    private int nativeButtonMask = 0;
    private native String nativeInspectThreeDsx(byte[] fileBytes);
    private native String nativeRunThreeDsx(byte[] fileBytes);
    private native String nativePrepareReadableCxi(byte[] fileBytes);
    private native String nativeGetEngineVersion();
    private native String nativeGetCoreStatus();
    private native String nativeTestDualCpu();
    private native String nativeGetMemoryStatus();
    private native boolean nativeStartAudioTestTone();
    private native int nativeReadAudio(short[] output);
    private AndroidPcmAudioOutput audioOutput;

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
        content.setPadding(dp(16), dp(24), dp(16), dp(24));
        content.setBackgroundColor(0xff101827);
        TextView title = new TextView(this);
        String appVersion = "version inconnue";
        try {
            appVersion = getPackageManager().getPackageInfo(getPackageName(), 0).versionName;
        } catch (android.content.pm.PackageManager.NameNotFoundException ignored) { }
        title.setText("CYBER3DS " + appVersion);
        title.setTextSize(28);
        title.setTextColor(0xfff4f7ff);
        title.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        title.setGravity(Gravity.CENTER);
        content.addView(title);
        TextView subtitle = new TextView(this);
        subtitle.setText("Émulateur 3DS • Prototype en développement");
        subtitle.setTextColor(0xffb8c8df);
        subtitle.setGravity(Gravity.CENTER);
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
        refreshButton.setOnClickListener(view -> refreshDiagnostics());
        content.addView(refreshButton);
        statusInfo = new TextView(this);
        statusInfo.setTextSize(13);
        statusInfo.setPadding(dp(14), dp(12), dp(14), dp(12));
        android.graphics.drawable.GradientDrawable statusBackground =
                new android.graphics.drawable.GradientDrawable();
        statusBackground.setColor(0xff17263a);
        statusBackground.setCornerRadius(dp(14));
        statusBackground.setStroke(dp(1), 0xff2c4566);
        statusInfo.setBackground(statusBackground);
        content.addView(statusInfo);
        graphicsInfo = new TextView(this);
        graphicsInfo.setText("Test GPU non lancé. Il peut être démarré à la demande.");
        graphicsInfo.setTextSize(14);
        graphicsInfo.setPadding(0, 18, 0, 0);
        content.addView(graphicsInfo);
        gpuTestButton = new Button(this);
        gpuTestButton.setText("Tester le GPU");
        gpuTestButton.setOnClickListener(view -> startGpuTest());
        content.addView(gpuTestButton);
        Button audioTestButton = new Button(this);
        audioTestButton.setText("Tester la sortie audio Android");
        audioTestButton.setOnClickListener(view -> {
            if (!NATIVE_LIBRARY_LOADED) {
                statusInfo.setText("Test audio indisponible : noyau natif non chargé.");
                return;
            }
            if (audioOutput == null) {
                audioOutput = new AndroidPcmAudioOutput(new AndroidPcmAudioOutput.Source() {
                    @Override public boolean startTestTone() { return nativeStartAudioTestTone(); }
                    @Override public int read(short[] destination) { return nativeReadAudio(destination); }
                });
            }
            if (audioOutput.startTestTone()) {
                statusInfo.setText("Signal de test envoyé vers AudioTrack. Ce test ne représente pas encore le son d'un jeu 3DS.");
            } else {
                statusInfo.setText("Impossible de démarrer le test audio Android.");
            }
        });
        content.addView(audioTestButton);
        Button homebrewButton = new Button(this);
        homebrewButton.setText("Charger et tester un homebrew 3DSX");
        homebrewButton.setOnClickListener(view -> selectHomebrewFile());
        content.addView(homebrewButton);
        Button cxiButton = new Button(this);
        cxiButton.setText("Préparer et tester l’exécution ARM11 CXI (limité)");
        cxiButton.setOnClickListener(view -> selectReadableCxiFile());
        content.addView(cxiButton);
        Button previewButton = new Button(this);
        previewButton.setText("Afficher les deux écrans de test");
        android.widget.ImageView preview = new android.widget.ImageView(this);
        preview.setAdjustViewBounds(true);
        preview.setScaleType(android.widget.ImageView.ScaleType.FIT_CENTER);
        preview.setVisibility(View.GONE);
        android.widget.ImageView lower = new android.widget.ImageView(this);
        lower.setAdjustViewBounds(true);
        lower.setScaleType(android.widget.ImageView.ScaleType.FIT_CENTER);
        lower.setVisibility(View.GONE);
        preview.setOnTouchListener((view, event) -> {
            if (event.getAction() == android.view.MotionEvent.ACTION_DOWN
                    || event.getAction() == android.view.MotionEvent.ACTION_MOVE
                    || event.getAction() == android.view.MotionEvent.ACTION_UP
                    || event.getAction() == android.view.MotionEvent.ACTION_CANCEL) {
                android.graphics.drawable.Drawable drawable = preview.getDrawable();
                if (drawable == null || preview.getWidth() == 0 || preview.getHeight() == 0) return true;
                float imageWidth = drawable.getIntrinsicWidth();
                float imageHeight = drawable.getIntrinsicHeight();
                float scale = Math.min(preview.getWidth() / imageWidth, preview.getHeight() / imageHeight);
                float left = (preview.getWidth() - imageWidth * scale) / 2f;
                float top = (preview.getHeight() - imageHeight * scale) / 2f;
                float imageX = (event.getX() - left) / scale;
                float imageY = (event.getY() - top) / scale;
                boolean inside = imageX >= 40 && imageX < 360 && imageY >= 240 && imageY < 480;
                boolean pressed = event.getAction() != android.view.MotionEvent.ACTION_UP
                        && event.getAction() != android.view.MotionEvent.ACTION_CANCEL;
                if (NATIVE_LIBRARY_LOADED) {
                    nativeUpdateTouch(inside ? (int) imageX - 40 : 0,
                            inside ? (int) imageY - 240 : 0, inside && pressed);
                    statusInfo.setText(nativeGetInputSnapshot());
                }
                return true;
            }
            return true;
        });
        previewButton.setOnClickListener(view -> {
            if (!NATIVE_LIBRARY_LOADED) {
                statusInfo.setText("Aperçu indisponible : noyau non chargé.");
                return;
            }
            try {
                int[] pixels = nativeDualScreenPreview();
                if (pixels == null || pixels.length != 400 * 480) {
                    statusInfo.setText("Aperçu combiné indisponible.");
                    return;
                }
                preview.setImageBitmap(android.graphics.Bitmap.createBitmap(
                        pixels, 400, 480, android.graphics.Bitmap.Config.ARGB_8888));
                preview.setVisibility(View.VISIBLE);
                lower.setVisibility(View.GONE);
                statusInfo.setText("Deux écrans réunis : touche la zone inférieure pour tester l'entrée tactile.");
            } catch (UnsatisfiedLinkError error) {
                statusInfo.setText("Fonction d’aperçu indisponible.");
            }
        });
        Button demoButton = new Button(this);
        demoButton.setText("Jouer au mini-jeu tactile Android");
        demoButton.setOnClickListener(view -> TouchDemo.show(this));
        content.addView(demoButton);
        content.addView(previewButton);
        content.addView(preview);
        content.addView(lower);
        // Keep the main action visible before the technical diagnostics.
        content.removeView(homebrewButton);
        content.addView(homebrewButton, 2);
        homebrewButton.setText("Ouvrir un homebrew .3dsx (32 Mo max)");
        Button displayTestButton = new Button(this);
        displayTestButton.setText("Tester l’affichage 3DSX intégré");
        displayTestButton.setOnClickListener(view -> runBuiltInDisplayTest(displayTestButton));
        content.addView(displayTestButton, content.indexOfChild(homebrewButton) + 1);
        Button dualCpuTestButton = new Button(this);
        dualCpuTestButton.setText("Tester ARM9 / ARM11");
        dualCpuTestButton.setOnClickListener(view -> {
            if (!NATIVE_LIBRARY_LOADED) {
                statusInfo.setText("Bibliothèque native indisponible.");
                return;
            }
            dualCpuTestButton.setEnabled(false);
            diagnosticsExecutor.execute(() -> {
                String result = nativeTestDualCpu();
                mainHandler.post(() -> {
                    if (!isFinishing() && !isDestroyed()) {
                        statusInfo.setText(result);
                        dualCpuTestButton.setEnabled(true);
                    }
                });
            });
        });
        content.addView(dualCpuTestButton, content.indexOfChild(displayTestButton) + 1);
        TextView gameSupportNote = new TextView(this);
        gameSupportNote.setText("Chargement actuel : homebrews .3dsx uniquement (32 Mo maximum). Les fichiers de jeux .3ds/.cci/.cia ne sont pas pris en charge par ce chargeur.");
        gameSupportNote.setTextColor(0xffb8c8df);
        gameSupportNote.setTextSize(13);
        gameSupportNote.setPadding(dp(4), dp(4), dp(4), dp(10));
        content.addView(gameSupportNote, content.indexOfChild(homebrewButton) + 1);
        // Keep technical details optional on small screens.
        Button detailsButton = new Button(this);
        detailsButton.setText("Afficher les détails de l’appareil");
        deviceInfo.setVisibility(View.GONE);
        feasibilityInfo.setVisibility(View.GONE);
        detailsButton.setOnClickListener(view -> {
            boolean show = deviceInfo.getVisibility() != View.VISIBLE;
            deviceInfo.setVisibility(show ? View.VISIBLE : View.GONE);
            feasibilityInfo.setVisibility(show ? View.VISIBLE : View.GONE);
            detailsButton.setText(show ? "Masquer les détails de l’appareil"
                    : "Afficher les détails de l’appareil");
        });
        content.addView(detailsButton, content.indexOfChild(deviceInfo));
        // Group optional prototype tools to keep the home screen compact.
        Button toolsButton = new Button(this);
        toolsButton.setText("Afficher les outils de test");
        content.addView(toolsButton, content.indexOfChild(refreshButton));
        View[] tools = {refreshButton, graphicsInfo, gpuTestButton, audioTestButton,
                demoButton, previewButton};
        for (View tool : tools) tool.setVisibility(View.GONE);
        toolsButton.setOnClickListener(view -> {
            boolean show = refreshButton.getVisibility() != View.VISIBLE;
            for (View tool : tools) tool.setVisibility(show ? View.VISIBLE : View.GONE);
            if (!show) {
                preview.setVisibility(View.GONE);
                lower.setVisibility(View.GONE);
            }
            toolsButton.setText(show ? "Masquer les outils de test" : "Afficher les outils de test");
        });
        TextView statusHeading = new TextView(this);
        statusHeading.setText("État du prototype");
        statusHeading.setTextSize(18);
        statusHeading.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        statusHeading.setPadding(0, dp(18), 0, dp(4));
        content.addView(statusHeading, content.indexOfChild(statusInfo));
        TextView toolsHeading = new TextView(this);
        toolsHeading.setText("Outils de développement");
        toolsHeading.setTextSize(18);
        toolsHeading.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        toolsHeading.setPadding(0, dp(16), 0, dp(4));
        content.addView(toolsHeading, content.indexOfChild(toolsButton));
        styleInterface(content);
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.addView(content);
        setContentView(scroll);
        statusInfo.setText("Prêt. Les diagnostics seront chargés après l’affichage de cet écran.");
        content.post(this::refreshDiagnostics);
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    private void styleInterface(LinearLayout layout) {
        for (int i = 0; i < layout.getChildCount(); i++) {
            View child = layout.getChildAt(i);
            if (child instanceof Button) {
                Button button = (Button) child;
                android.graphics.drawable.GradientDrawable background =
                        new android.graphics.drawable.GradientDrawable();
                background.setColor(0xff245baf);
                background.setCornerRadius(dp(12));
                button.setBackground(background);
                button.setTextColor(0xffffffff);
                button.setAllCaps(false);
                button.setMinHeight(dp(48));
                button.setPadding(dp(12), dp(8), dp(12), dp(8));
                LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
                        LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
                params.topMargin = dp(6);
                button.setLayoutParams(params);
            } else if (child instanceof TextView && i > 1) {
                TextView label = (TextView) child;
                label.setTextColor(0xffdce7f7);
            }
        }
    }

    private static int mapAndroidKey(int keyCode) {
        switch (keyCode) {
            case KeyEvent.KEYCODE_BUTTON_A: return 1 << 0;
            case KeyEvent.KEYCODE_BUTTON_B: return 1 << 1;
            case KeyEvent.KEYCODE_BUTTON_SELECT: return 1 << 2;
            case KeyEvent.KEYCODE_BUTTON_START: return 1 << 3;
            case KeyEvent.KEYCODE_DPAD_RIGHT: return 1 << 4;
            case KeyEvent.KEYCODE_DPAD_LEFT: return 1 << 5;
            case KeyEvent.KEYCODE_DPAD_UP: return 1 << 6;
            case KeyEvent.KEYCODE_DPAD_DOWN: return 1 << 7;
            case KeyEvent.KEYCODE_BUTTON_R1: return 1 << 8;
            case KeyEvent.KEYCODE_BUTTON_L1: return 1 << 9;
            case KeyEvent.KEYCODE_BUTTON_X: return 1 << 10;
            case KeyEvent.KEYCODE_BUTTON_Y: return 1 << 11;
            default: return 0;
        }
    }

    private static final int REQUEST_HOMEBREW_3DSX = 3103;
    private static final int REQUEST_READABLE_CXI = 3104;
    private static final int MAX_EXECUTABLE_FILE_BYTES = 32 * 1024 * 1024;

    private void selectReadableCxiFile() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        intent.putExtra(Intent.EXTRA_TITLE, "Sélectionner une partition CXI lisible");
        startActivityForResult(intent, REQUEST_READABLE_CXI);
    }

    private void runBuiltInDisplayTest(Button button) {
        if (!NATIVE_LIBRARY_LOADED) {
            statusInfo.setText("Test indisponible : noyau natif non chargé.");
            return;
        }
        button.setEnabled(false);
        statusInfo.setText("Exécution du test synthétique intégré…");
        diagnosticsExecutor.execute(() -> {
            String report;
            try {
                report = nativeRunThreeDsx(DisplayTestFixture.build());
            } catch (UnsatisfiedLinkError | RuntimeException error) {
                report = "Test intégré impossible : " + error.getMessage();
            }
            final String result = report;
            mainHandler.post(() -> {
                if (isFinishing() || (Build.VERSION.SDK_INT >= 17 && isDestroyed())) return;
                button.setEnabled(true);
                statusInfo.setText(result);
                showPrototypeFrame();
            });
        });
    }

    private String getDocumentDisplayName(Uri uri) {\n        try (Cursor cursor = getContentResolver().query(uri,\n                new String[]{OpenableColumns.DISPLAY_NAME}, null, null, null)) {\n            if (cursor != null && cursor.moveToFirst()) {\n                int index = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME);\n                if (index >= 0) return cursor.getString(index);\n            }\n        } catch (RuntimeException ignored) { }\n        return null;\n    }\n\n    private void selectHomebrewFile() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        intent.putExtra(Intent.EXTRA_TITLE, "Sélectionner un homebrew 3DSX");
        startActivityForResult(intent, REQUEST_HOMEBREW_3DSX);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if ((requestCode != REQUEST_HOMEBREW_3DSX && requestCode != REQUEST_READABLE_CXI) || resultCode != RESULT_OK
                || data == null || data.getData() == null) return;
        if (!NATIVE_LIBRARY_LOADED) {
            statusInfo.setText("Chargement impossible : noyau natif non chargé.");
            return;
        }
        final boolean isCxi = requestCode == REQUEST_READABLE_CXI;
        statusInfo.setText(isCxi ? "Inspection et préparation de la partition CXI lisible…"
                : "Chargement et test d’exécution ARM limité du 3DSX…");
        final Uri uri = data.getData();
        diagnosticsExecutor.execute(() -> {
            String report;
            try (InputStream input = getContentResolver().openInputStream(uri);
                 ByteArrayOutputStream output = new ByteArrayOutputStream()) {
                if (input == null) throw new IOException("Fichier inaccessible.");
                byte[] chunk = new byte[8192];
                int count;
                while ((count = input.read(chunk)) != -1) {
                    if (output.size() > MAX_EXECUTABLE_FILE_BYTES - count)
                        throw new IOException("Fichier trop volumineux (limite : 32 Mo).");
                    output.write(chunk, 0, count);
                }
                report = isCxi ? nativePrepareReadableCxi(output.toByteArray())
                        : nativeRunThreeDsx(output.toByteArray());
            } catch (IOException | SecurityException | OutOfMemoryError error) {
                report = (isCxi ? "Lecture CXI impossible : " : "Lecture 3DSX impossible : ") + error.getMessage();
            } catch (UnsatisfiedLinkError error) {
                report = "Analyse native indisponible.";
            }
            final String result = report;
            mainHandler.post(() -> {
                if (!isFinishing() && (Build.VERSION.SDK_INT < 17 || !isDestroyed())) {
                    statusInfo.setText(result);
                    if (!isCxi) showPrototypeFrame();
                }
            });
        });
    }

    // Display the last synthetic service frame, not a 3DS GPU render.
    private void showPrototypeFrame() {
        try {
            int[] pixels = nativePrototypeFrame();
            if (pixels == null || pixels.length != 400 * 480) return;
            android.widget.ImageView image = new android.widget.ImageView(this);
            image.setAdjustViewBounds(true);
            image.setScaleType(android.widget.ImageView.ScaleType.FIT_CENTER);
            image.setImageBitmap(android.graphics.Bitmap.createBitmap(
                    pixels, 400, 480, android.graphics.Bitmap.Config.ARGB_8888));
            new android.app.AlertDialog.Builder(this)
                    .setTitle("Affichage synthétique 3DSX")
                    .setView(image)
                    .setPositiveButton("Fermer", null)
                    .show();
        } catch (UnsatisfiedLinkError | OutOfMemoryError error) {
            statusInfo.setText(statusInfo.getText() + "\\nAperçu synthétique indisponible.");
        }
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        int bit = mapAndroidKey(event.getKeyCode());
        if (bit == 0 || !NATIVE_LIBRARY_LOADED) return super.dispatchKeyEvent(event);
        if (event.getAction() == KeyEvent.ACTION_DOWN) nativeButtonMask |= bit;
        else if (event.getAction() == KeyEvent.ACTION_UP) nativeButtonMask &= ~bit;
        else return super.dispatchKeyEvent(event);
        nativeUpdateButtons(nativeButtonMask);
        statusInfo.setText(nativeGetInputSnapshot());
        return true;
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
            @Override public void onSurfaceCreated(GL10 gl, EGLConfig config) {
                final String version = gl.glGetString(GL10.GL_VERSION);
                final String renderer = gl.glGetString(GL10.GL_RENDERER);
                runOnUiThread(() -> {
                    graphicsInfo.setText("OpenGL ES : " + version + "\nGPU renderer : " + renderer);
                    gpuTestButton.setText("Test GPU terminé");
                    gpuTestButton.setEnabled(true);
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
        diagnosticsExecutor.execute(() -> {
            final String deviceReport = buildDeviceReport();
            final String feasibilityReport = buildFeasibilityReport();
            final String nativeReport = "Diagnostic actualisé avec les données actuelles du téléphone.\n"
                    + "Noyau natif : " + getNativeEngineVersion() + "\n"
                    + "État : " + getNativeCoreStatus() + "\n"
                    + "Mémoire native : " + getNativeMemoryStatus();
            mainHandler.post(() -> {
                if (isFinishing() || (Build.VERSION.SDK_INT >= 17 && isDestroyed())) return;
                deviceInfo.setText(deviceReport);
                feasibilityInfo.setText(feasibilityReport);
                statusInfo.setText(nativeReport);
            });
        });
    }

    @Override protected void onDestroy() {
        if (audioOutput != null) audioOutput.stop();
        diagnosticsExecutor.shutdownNow();
        super.onDestroy();
    }
    private String getNativeEngineVersion() {
        if (!NATIVE_LIBRARY_LOADED) return "indisponible (bibliothèque native non chargée)";
        try { return nativeGetEngineVersion(); }
        catch (UnsatisfiedLinkError error) { return "indisponible (fonction native absente)"; }
    }
    private String getNativeCoreStatus() {
        if (!NATIVE_LIBRARY_LOADED) return "indisponible (bibliothèque native non chargée)";
        try { return nativeGetCoreStatus(); }
        catch (UnsatisfiedLinkError error) { return "indisponible (fonction native absente)"; }
    }
    private String getNativeMemoryStatus() {
        if (!NATIVE_LIBRARY_LOADED) return "indisponible (bibliothèque native non chargée)";
        try { return nativeGetMemoryStatus(); }
        catch (UnsatisfiedLinkError error) { return "indisponible (fonction native absente)"; }
    }
    private String buildDeviceReport() {
        StringBuilder report = new StringBuilder();
        report.append("Appareil : ").append(Build.MANUFACTURER).append(" ").append(Build.MODEL).append("\n");
        report.append("Android : ").append(Build.VERSION.RELEASE).append(" (API ").append(Build.VERSION.SDK_INT).append(")\n");
        report.append("ABI : ");
        if (Build.VERSION.SDK_INT >= 21) {
            for (String abi : Build.SUPPORTED_ABIS) report.append(abi).append(" ");
        } else report.append(Build.CPU_ABI);
        report.append("\nCœurs CPU visibles : ").append(Runtime.getRuntime().availableProcessors());
        ActivityManager manager = (ActivityManager) getSystemService(ACTIVITY_SERVICE);
        ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
        if (manager != null) {
            manager.getMemoryInfo(memory);
            report.append(String.format(Locale.US, "\nRAM totale : %.0f Mo", memory.totalMem / (1024.0 * 1024.0)));
            report.append(String.format(Locale.US, "\nRAM disponible : %.0f Mo", memory.availMem / (1024.0 * 1024.0)));
            report.append("\nAppareil déclaré à faible RAM : ").append(manager.isLowRamDevice() ? "oui" : "non");
        } else report.append("\nInformations RAM indisponibles.");
        report.append(String.format(Locale.US, "\nMémoire utilisée par l'app : %.1f Mo", Debug.getPss() / 1024.0));
        report.append("\nFonctionnalités Vulkan déclarées : ").append(getVulkanFeatureReport());
        return report.toString();
    }
    private String buildFeasibilityReport() {
        StringBuilder report = new StringBuilder("ÉVALUATION PRÉLIMINAIRE 3DS\n");
        boolean supports64Bit = false;
        if (Build.VERSION.SDK_INT >= 21) {
            for (String abi : Build.SUPPORTED_ABIS) if (abi.contains("64")) { supports64Bit = true; break; }
        }
        ActivityManager manager = (ActivityManager) getSystemService(ACTIVITY_SERVICE);
        ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
        long totalRam = 0;
        if (manager != null) { manager.getMemoryInfo(memory); totalRam = memory.totalMem; }
        if (!supports64Bit) report.append("Architecture détectée : 32 bits.\nAvertissement : les moteurs Android qui exigent 64 bits ne sont pas compatibles avec cette configuration.\n");
        else report.append("Architecture 64 bits détectée. Cela ne garantit pas la compatibilité d'un émulateur.\n");
        if (totalRam > 0) {
            report.append(String.format(Locale.US, "RAM totale détectée : %.1f Go.\n", totalRam / (1024.0 * 1024.0 * 1024.0)));
            if (totalRam < 4L * 1024L * 1024L * 1024L) report.append("Marge mémoire potentiellement limitée pour l'émulation 3DS.\n");
        } else report.append("Mémoire totale : information indisponible.\n");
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
                    if (feature.version > 0) vulkan.append(" (version ").append(feature.version).append(")");
                }
            }
            return vulkan.length() == 0 ? "aucune annoncée par Android (à confirmer par un test natif)" : vulkan.toString();
        } catch (RuntimeException exception) { return "lecture indisponible"; }
    }
}
