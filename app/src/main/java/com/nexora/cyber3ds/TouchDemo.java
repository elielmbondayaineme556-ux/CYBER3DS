package com.nexora.cyber3ds;

import android.app.Activity;
import android.app.AlertDialog;
import android.graphics.Color;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.util.Random;

/** Small Android touch game. This is not a 3DS emulator or a 3DSX program. */
final class TouchDemo {
    static void show(Activity activity) {
        LinearLayout layout = new LinearLayout(activity);
        layout.setOrientation(LinearLayout.VERTICAL);
        layout.setPadding(24, 24, 24, 24);
        TextView score = new TextView(activity);
        score.setGravity(Gravity.CENTER);
        score.setTextSize(20);
        score.setText("Score : 0 / 10");
        layout.addView(score);
        TextView instructions = new TextView(activity);
        instructions.setText("Touche la case colorée. Atteins 10 points !");
        instructions.setGravity(Gravity.CENTER);
        layout.addView(instructions);
        LinearLayout[] rows = new LinearLayout[3];
        Button[] cells = new Button[9];
        for (int r = 0; r < 3; r++) {
            rows[r] = new LinearLayout(activity);
            layout.addView(rows[r]);
            for (int c = 0; c < 3; c++) {
                Button cell = new Button(activity);
                cell.setText("");
                cell.setContentDescription("Case " + (r * 3 + c + 1));
                rows[r].addView(cell, new LinearLayout.LayoutParams(0, Math.round(64 * activity.getResources().getDisplayMetrics().density), 1));
                cells[r * 3 + c] = cell;
            }
        }
        Random random = new Random();
        int[] target = {random.nextInt(9)};
        int[] points = {0};
        Runnable paint = () -> {
            for (int i = 0; i < cells.length; i++) {
                cells[i].setBackgroundTintList(android.content.res.ColorStateList.valueOf(
                        i == target[0] ? Color.rgb(35, 180, 105) : Color.LTGRAY));
                cells[i].setText(i == target[0] ? "●" : "");
            }
        };
        AlertDialog dialog = new AlertDialog.Builder(activity)
                .setTitle("Mini-jeu tactile — Android")
                .setView(layout)
                .setPositiveButton("Rejouer", null)
                .setNegativeButton("Fermer", null)
                .create();
        for (int i = 0; i < cells.length; i++) {
            final int index = i;
            cells[i].setOnClickListener(view -> {
                if (points[0] >= 10 || index != target[0]) return;
                points[0]++;
                score.setText("Score : " + points[0] + " / 10");
                if (points[0] == 10) {
                    instructions.setText("Bravo ! Partie terminée.");
                    for (Button cell : cells) cell.setEnabled(false);
                    return;
                }
                target[0] = (target[0] + 1 + random.nextInt(8)) % 9;
                paint.run();
            });
        }
        paint.run();
        dialog.setOnShowListener(ignored -> dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(view -> {
            points[0] = 0;
            target[0] = random.nextInt(9);
            score.setText("Score : 0 / 10");
            instructions.setText("Touche la case colorée. Atteins 10 points !");
            for (Button cell : cells) cell.setEnabled(true);
            paint.run();
        }));
        dialog.show();
    }
    private TouchDemo() {}
}
