/**
 * @file        BuscadorIsos.java
 * @brief       Find the game where its files already live - no copying.
 *
 * Adapted from NFSMW-Recompiled-Mobile (GPL-3.0-or-later),
 * io.github.nfsmwrecomp.BuscadorIsos (Copyright the NFSMW-Recompiled-Mobile
 * authors), https://github.com/victorgbd/NFSMW-Recompiled-Mobile - same scan
 * rules and limits, adapted to Mini Ninjas: a folder that contains
 * default.xex, or an .iso image of at least 100 MB. GPL-3.0-or-later combined
 * work.
 */

package org.minininjas.android;

import android.content.Context;
import android.os.Environment;

import java.io.File;
import java.util.ArrayList;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;
import java.util.Set;

/**
 * Busca los archivos del juego en el almacenamiento interno y en las tarjetas
 * SD, para jugar desde donde ya estan, sin copiarlos a la carpeta de la app.
 * Necesita el acceso a todos los archivos (ver accesoTotal en Partidas); sin
 * el, no ve nada fuera de la app.
 *
 * Se mira hasta PROFUNDIDAD_MAX carpetas por debajo de cada raiz, sin Android/
 * (data y obb: ni se puede entrar ni hay juego) ni las carpetas ocultas, y con
 * un tope de carpetas y de tiempo para que un movil con muchos archivos no se
 * quede buscando.
 */
final class BuscadorIsos {

    private static final int PROFUNDIDAD_MAX = 6;
    private static final int CARPETAS_MAX = 20_000;
    private static final long TIEMPO_MAX_MS = 8_000;
    // Menos que esto no es una ISO de Xbox 360.
    private static final long TAMANO_MIN = 100L * 1024 * 1024;

    private BuscadorIsos() {
    }

    /** Lo que encontro buscar: donde esta el juego y como se llama lo que encontro. */
    static final class Encontrada {
        /** Carpeta con default.xex, o la .iso. */
        final File archivo;
        /** true si es una .iso (el SDK la monta), false si es una carpeta con default.xex. */
        final boolean esIso;

        Encontrada(File archivo, boolean esIso) {
            this.archivo = archivo;
            this.esIso = esIso;
        }

        String nombre() {
            return esIso ? archivo.getName() : archivo.getName();
        }
    }

    /** Las raices de cada almacenamiento: el interno y las tarjetas SD montadas. */
    static List<File> raices(Context ctx) {
        Set<File> raices = new LinkedHashSet<>();
        raices.add(Environment.getExternalStorageDirectory());
        // getExternalFilesDirs da <raiz>/Android/data/<paquete>/files de cada volumen.
        for (File f : ctx.getExternalFilesDirs(null)) {
            if (f == null) continue;
            String ruta = f.getAbsolutePath();
            int android = ruta.indexOf("/Android/data/");
            if (android > 0) raices.add(new File(ruta.substring(0, android)));
        }
        return new ArrayList<>(raices);
    }

    /**
     * Las carpetas con default.xex y las .iso del juego que haya, mas cercanas
     * primero. Igual que el original: se corta por tiempo y por numero de
     * carpetas.
     */
    static List<Encontrada> buscar(Context ctx) {
        List<Encontrada> encontradas = new ArrayList<>();
        long limite = System.currentTimeMillis() + TIEMPO_MAX_MS;
        int[] carpetas = {CARPETAS_MAX};
        for (File raiz : raices(ctx)) {
            buscarEn(raiz, 0, limite, carpetas, encontradas);
            if (System.currentTimeMillis() > limite || carpetas[0] <= 0) break;
        }
        return encontradas;
    }

    private static void buscarEn(File carpeta, int profundidad, long limite, int[] carpetas,
                                 List<Encontrada> encontradas) {
        if (profundidad > PROFUNDIDAD_MAX || carpetas[0] <= 0) return;
        if (System.currentTimeMillis() > limite) return;
        File[] hijos = carpeta.listFiles();
        if (hijos == null) return;
        for (File hijo : hijos) {
            if (carpetas[0] <= 0) return;
            carpetas[0]--;
            String nombre = hijo.getName();
            if (nombre.startsWith(".")) continue;
            if (hijo.isDirectory()) {
                if (nombre.equalsIgnoreCase("Android")) continue;
                if (new File(hijo, "default.xex").isFile()) {
                    encontradas.add(new Encontrada(hijo, false));
                    continue;  // no bajar: ya es una carpeta de juego
                }
                buscarEn(hijo, profundidad + 1, limite, carpetas, encontradas);
            } else if (nombre.toLowerCase(Locale.ROOT).endsWith(".iso")
                    && hijo.length() >= TAMANO_MIN) {
                encontradas.add(new Encontrada(hijo, true));
            }
        }
    }
}
