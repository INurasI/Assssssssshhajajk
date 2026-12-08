/**
 * @file        GameActivity.java
 * @brief       The game itself, in its own process (NativeActivity).
 *
 * Adapted from NFSMW-Recompiled-Mobile (GPL-3.0-or-later) GameActivity /
 * MotorNativo (Copyright the NFSMW-Recompiled-Mobile authors): the game runs
 * in a separate :juego process - native libraries cannot be reloaded, so each
 * run starts clean - and the chosen game root reaches the native engine as an
 * environment variable (MotorNativo uses Os.setenv the same way).
 * GPL-3.0-or-later combined work.
 */

package org.minininjas.android;

import android.app.NativeActivity;
import android.os.Bundle;
import android.system.Os;
import android.util.Log;

public class GameActivity extends NativeActivity {

    private static final String ETIQUETA = "minininjas";

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // Antes de que el motor nativo arranque (super.onCreate lanza
        // android_main): el motor lee MINININJAS_GAME_ROOT para saber donde
        // estan los archivos del juego (src/minininjas_app.h, OnConfigurePaths).
        String raiz = getIntent().getStringExtra("raiz");
        if (raiz != null && !raiz.isEmpty()) {
            try {
                Os.setenv("MINININJAS_GAME_ROOT", raiz, true);
            } catch (Exception e) {
                Log.e(ETIQUETA, "setenv failed", e);
            }
            Log.i(ETIQUETA, "game root (launcher): " + raiz);
        }
        super.onCreate(savedInstanceState);
    }
}
