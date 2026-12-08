/**
 * @file        LauncherActivity.java
 * @brief       Launcher screen: find the game where it is and start it.
 *
 * Adapted from NFSMW-Recompiled-Mobile (GPL-3.0-or-later) SetupActivity /
 * Partidas (Copyright the NFSMW-Recompiled-Mobile authors),
 * https://github.com/victorgbd/NFSMW-Recompiled-Mobile - same flow as that
 * port's home screen: ask for "All files access", scan the storage with the
 * BuscadorIsos rules, show the list, remember the last choice and launch the
 * game in its own process. GPL-3.0-or-later combined work.
 */

package org.minininjas.android;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ListView;
import android.widget.TextView;

import java.io.File;
import java.util.ArrayList;
import java.util.List;

public class LauncherActivity extends Activity {

    private static final String AJUSTES = "lanzador";
    private static final String ULTIMA_RUTA = "ultima_ruta";

    private TextView estado;
    private ArrayAdapter<String> adaptador;
    private final List<BuscadorIsos.Encontrada> resultados = new ArrayList<>();

    /** Como en el original (Partidas.accesoTotal): acceso a todos los archivos. */
    private boolean accesoTotal() {
        if (Build.VERSION.SDK_INT >= 30) {
            return Environment.isExternalStorageManager();
        }
        return checkSelfPermission(android.Manifest.permission.WRITE_EXTERNAL_STORAGE)
                == PackageManager.PERMISSION_GRANTED;
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        LinearLayout raiz = new LinearLayout(this);
        raiz.setOrientation(LinearLayout.VERTICAL);
        raiz.setPadding(48, 48, 48, 48);
        raiz.setBackgroundColor(0xFF1A1A20);

        TextView titulo = new TextView(this);
        titulo.setText(R.string.app_name);
        titulo.setTextSize(28);
        titulo.setTextColor(0xFFF2F2F2);
        titulo.setGravity(Gravity.START);
        raiz.addView(titulo, nuevoParams());

        estado = new TextView(this);
        estado.setTextSize(16);
        estado.setTextColor(0xFFB0B0C0);
        raiz.addView(estado, nuevoParams());

        ListView lista = new ListView(this);
        adaptador = new ArrayAdapter<String>(this, android.R.layout.simple_list_item_1) {
            @Override
            public View getView(int position, View convertView, ViewGroup parent) {
                TextView v = (TextView) super.getView(position, convertView, parent);
                v.setTextColor(0xFFE8E8F0);
                v.setTextSize(18);
                v.setPadding(24, 28, 24, 28);
                return v;
            }
        };
        lista.setAdapter(adaptador);
        lista.setOnItemClickListener(new AdapterView.OnItemClickListener() {
            @Override
            public void onItemClick(AdapterView<?> parent, View view, int position, long id) {
                lanzar(resultados.get(position));
            }
        });
        LinearLayout.LayoutParams lpLista = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1.0f);
        raiz.addView(lista, lpLista);

        LinearLayout botones = new LinearLayout(this);
        botones.setOrientation(LinearLayout.HORIZONTAL);
        Button permiso = new Button(this);
        permiso.setText(R.string.permiso);
        permiso.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) { pedirPermiso(); }
        });
        botones.addView(permiso);
        Button buscar = new Button(this);
        buscar.setText(R.string.buscar);
        buscar.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) { buscar(); }
        });
        botones.addView(buscar);
        raiz.addView(botones, nuevoParams());

        setContentView(raiz);
    }

    @Override
    protected void onResume() {
        super.onResume();
        buscar();
    }

    private LinearLayout.LayoutParams nuevoParams() {
        return new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
    }

    /** Igual que el original: la pagina de "acceso a todos los archivos" de Android 11+. */
    private void pedirPermiso() {
        if (Build.VERSION.SDK_INT >= 30) {
            try {
                Intent i = new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION);
                i.setData(Uri.parse("package:" + getPackageName()));
                startActivity(i);
            } catch (Exception e) {
                Intent i = new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS);
                i.setData(Uri.parse("package:" + getPackageName()));
                startActivity(i);
            }
        } else {
            requestPermissions(new String[]{
                    android.Manifest.permission.READ_EXTERNAL_STORAGE,
                    android.Manifest.permission.WRITE_EXTERNAL_STORAGE}, 4242);
        }
    }

    private void buscar() {
        if (!accesoTotal()) {
            estado.setText(R.string.sin_permiso);
            adaptador.clear();
            resultados.clear();
            return;
        }
        estado.setText(R.string.buscando);
        adaptador.clear();
        resultados.clear();
        new Thread(new Runnable() {
            @Override
            public void run() {
                final List<BuscadorIsos.Encontrada> encontradas = BuscadorIsos.buscar(
                        LauncherActivity.this);
                runOnUiThread(new Runnable() {
                    @Override
                    public void run() {
                        resultados.addAll(encontradas);
                        for (BuscadorIsos.Encontrada e : encontradas) {
                            adaptador.add(e.nombre() + "\n" + e.archivo.getAbsolutePath());
                        }
                        if (encontradas.isEmpty()) {
                            estado.setText(R.string.nada);
                        } else {
                            estado.setText(getString(R.string.encontrados, encontradas.size()));
                        }
                    }
                });
            }
        }).start();
    }

    /** Recuerda la ultima eleccion (como Ajustes del original) y arranca el juego. */
    private void lanzar(BuscadorIsos.Encontrada e) {
        SharedPreferences sp = getSharedPreferences(AJUSTES, Context.MODE_PRIVATE);
        sp.edit().putString(ULTIMA_RUTA, e.archivo.getAbsolutePath()).apply();
        Intent i = new Intent(this, GameActivity.class);
        i.putExtra("raiz", e.archivo.getAbsolutePath());
        startActivity(i);
    }
}
