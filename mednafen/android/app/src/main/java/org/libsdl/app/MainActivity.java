package org.libsdl.app;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.graphics.Color;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import android.view.Gravity;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;

public class MainActivity extends Activity {
    private static final int REQUEST_CUE = 1;
    private static final int REQUEST_GAME_FOLDER = 2;
    private static final int REQUEST_BIOS = 3;
    private static final int REQUEST_CONFIG = 4;
    private static final String PREFERENCES = "mednafen_launcher";
    private static final String KEY_CUE_URI = "cue_uri";
    private static final String KEY_CUE_NAME = "cue_name";
    private static final String KEY_FOLDER_URI = "folder_uri";
    private static final String KEY_FOLDER_NAME = "folder_name";
    private static final String KEY_MULTITAP = "multitap";
    private static final String KEY_DISABLE_AUDIO = "disable_audio";
    private static final String KEY_AUDIO_DELAY_MS = "audio_delay_ms";
    private static final String KEY_NETPLAY_GAMEKEY = "netplay_gamekey";
    private static final String KEY_NETPLAY_HOST = "netplay_host";
    private static final String KEY_NETPLAY_NICK = "netplay_nick";
    private static final String KEY_NETPLAY_PASSWORD = "netplay_password";
    private static final String KEY_NETPLAY_CONNECT = "netplay_connect";
    private static final String KEY_READ_EXTERNAL_CONFIG = "read_external_config";
    private static final String KEY_EXTERNAL_CONFIG_NAME = "external_config_name";
    private static final String KEY_DEFAULTS_VERSION = "defaults_version";
    private static final int CURRENT_DEFAULTS_VERSION = 1;
    private static final String DEFAULT_NETPLAY_GAMEKEY = "14478";
    private static final String DEFAULT_NETPLAY_HOST = "mednafen-peru.ddns.net";
    private static final String PREVIOUS_DEFAULT_NETPLAY_HOST = "netplay.fobby.net";
    private static final String DEFAULT_NETPLAY_NICK = "Nickname";

    private TextView selectedCue;
    private TextView selectedFolder;
    private TextView biosStatus;
    private TextView selectedExternalConfig;
    private CheckBox multitapOption;
    private CheckBox disableAudioOption;
    private EditText audioDelayInput;
    private CheckBox externalConfigOption;
    private EditText netplayGameKey;
    private EditText netplayHost;
    private EditText netplayNick;
    private EditText netplayPassword;
    private CheckBox netplayOption;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        layout.setGravity(Gravity.CENTER);
        int padding = dp(28);
        layout.setPadding(padding, padding, padding, padding);
        layout.setBackgroundColor(Color.rgb(12, 18, 30));

        ScrollView scrollView = new ScrollView(this);
        scrollView.setFillViewport(true);
        scrollView.setBackgroundColor(Color.rgb(12, 18, 30));

        TextView title = new TextView(this);
        title.setText("Mednafen PSX");
        title.setTextColor(Color.WHITE);
        title.setTextSize(30);
        title.setGravity(Gravity.CENTER);
        layout.addView(title, matchWrap());

        TextView instructions = new TextView(this);
        instructions.setText("Selecciona el CUE y la carpeta que contiene sus pistas.");
        instructions.setTextColor(Color.LTGRAY);
        instructions.setTextSize(17);
        instructions.setGravity(Gravity.CENTER);
        instructions.setPadding(0, dp(16), 0, dp(24));
        layout.addView(instructions, matchWrap());

        Button chooseCue = new Button(this);
        chooseCue.setText("Seleccionar archivo CUE");
        chooseCue.setOnClickListener(view -> openCuePicker());
        layout.addView(chooseCue, matchWrap());

        selectedCue = new TextView(this);
        selectedCue.setTextColor(Color.WHITE);
        selectedCue.setTextSize(15);
        selectedCue.setGravity(Gravity.CENTER);
        selectedCue.setPadding(0, dp(12), 0, dp(12));
        layout.addView(selectedCue, matchWrap());

        Button chooseFolder = new Button(this);
        chooseFolder.setText("Seleccionar carpeta del juego");
        chooseFolder.setOnClickListener(view -> openFolderPicker());
        layout.addView(chooseFolder, matchWrap());

        selectedFolder = new TextView(this);
        selectedFolder.setTextColor(Color.WHITE);
        selectedFolder.setTextSize(15);
        selectedFolder.setGravity(Gravity.CENTER);
        selectedFolder.setPadding(0, dp(12), 0, dp(12));
        layout.addView(selectedFolder, matchWrap());

        Button chooseBios = new Button(this);
        chooseBios.setText("Importar BIOS SCPH-5501 (Norteamérica)");
        chooseBios.setOnClickListener(view -> openBiosPicker());
        layout.addView(chooseBios, matchWrap());

        biosStatus = new TextView(this);
        biosStatus.setTextColor(Color.LTGRAY);
        biosStatus.setTextSize(14);
        biosStatus.setGravity(Gravity.CENTER);
        biosStatus.setPadding(0, dp(8), 0, dp(8));
        layout.addView(biosStatus, matchWrap());

        Button chooseConfig = new Button(this);
        chooseConfig.setText("Seleccionar archivo CFG");
        chooseConfig.setOnClickListener(view -> openConfigPicker());
        layout.addView(chooseConfig, matchWrap());

        selectedExternalConfig = new TextView(this);
        selectedExternalConfig.setTextColor(Color.LTGRAY);
        selectedExternalConfig.setTextSize(14);
        selectedExternalConfig.setGravity(Gravity.CENTER);
        selectedExternalConfig.setPadding(0, dp(8), 0, dp(8));
        layout.addView(selectedExternalConfig, matchWrap());

        externalConfigOption = new CheckBox(this);
        externalConfigOption.setText("Leer CFG externo");
        externalConfigOption.setTextColor(Color.WHITE);
        layout.addView(externalConfigOption, matchWrap());

        TextView netplayTitle = new TextView(this);
        netplayTitle.setText("Configuración online");
        netplayTitle.setTextColor(Color.WHITE);
        netplayTitle.setTextSize(18);
        netplayTitle.setPadding(0, dp(12), 0, dp(4));
        layout.addView(netplayTitle, matchWrap());

        netplayGameKey = createTextInput("Clave de juego (netplay.gamekey)",
                android.text.InputType.TYPE_CLASS_TEXT);
        layout.addView(netplayGameKey, matchWrap());

        netplayHost = createTextInput("Servidor (netplay.host)",
                android.text.InputType.TYPE_CLASS_TEXT | android.text.InputType.TYPE_TEXT_VARIATION_URI);
        layout.addView(netplayHost, matchWrap());

        netplayNick = createTextInput("Apodo (netplay.nick)",
                android.text.InputType.TYPE_CLASS_TEXT);
        layout.addView(netplayNick, matchWrap());

        netplayPassword = createTextInput("Contraseña (netplay.password)",
                android.text.InputType.TYPE_CLASS_TEXT | android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD);
        layout.addView(netplayPassword, matchWrap());

        netplayOption = new CheckBox(this);
        netplayOption.setText("Iniciar online");
        netplayOption.setTextColor(Color.WHITE);
        layout.addView(netplayOption, matchWrap());

        multitapOption = new CheckBox(this);
        multitapOption.setText("Activar multitap");
        multitapOption.setTextColor(Color.WHITE);
        layout.addView(multitapOption, matchWrap());

        disableAudioOption = new CheckBox(this);
        disableAudioOption.setText("Desactivar audio");
        disableAudioOption.setTextColor(Color.WHITE);
        layout.addView(disableAudioOption, matchWrap());

        audioDelayInput = createTextInput(
                "Retraso del audio frente al video en ms (0-10000)",
                android.text.InputType.TYPE_CLASS_NUMBER);
        layout.addView(audioDelayInput, matchWrap());

        Button startGame = new Button(this);
        startGame.setText("Iniciar juego");
        startGame.setOnClickListener(view -> startGame());
        layout.addView(startGame, matchWrap());

        scrollView.addView(layout, new ScrollView.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT));
        setContentView(scrollView);
        migrateDefaults();
        restoreSelection();
        multitapOption.setChecked(getPreferences(MODE_PRIVATE).getBoolean(KEY_MULTITAP, true));
        multitapOption.setOnCheckedChangeListener((button, checked) ->
                getPreferences(MODE_PRIVATE).edit().putBoolean(KEY_MULTITAP, checked).apply());
        disableAudioOption.setChecked(getPreferences(MODE_PRIVATE)
                .getBoolean(KEY_DISABLE_AUDIO, false));
        disableAudioOption.setOnCheckedChangeListener((button, checked) -> {
            getPreferences(MODE_PRIVATE).edit().putBoolean(KEY_DISABLE_AUDIO, checked).apply();
            audioDelayInput.setEnabled(!checked);
        });
        audioDelayInput.setEnabled(!disableAudioOption.isChecked());
        netplayOption.setChecked(getPreferences(MODE_PRIVATE).getBoolean(KEY_NETPLAY_CONNECT, true));
        netplayOption.setOnCheckedChangeListener((button, checked) ->
                getPreferences(MODE_PRIVATE).edit().putBoolean(KEY_NETPLAY_CONNECT, checked).apply());
        externalConfigOption.setChecked(getPreferences(MODE_PRIVATE)
                .getBoolean(KEY_READ_EXTERNAL_CONFIG, false));
        externalConfigOption.setOnCheckedChangeListener((button, checked) -> {
            getPreferences(MODE_PRIVATE).edit()
                    .putBoolean(KEY_READ_EXTERNAL_CONFIG, checked).apply();
            updateConfigDependentControls();
        });
        updateConfigDependentControls();
        updateBiosStatus();
    }

    private void openCuePicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        try {
            startActivityForResult(intent, REQUEST_CUE);
        } catch (android.content.ActivityNotFoundException exception) {
            Toast.makeText(this, "No se encontró un selector de archivos.", Toast.LENGTH_LONG).show();
        }
    }

    private void openFolderPicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        try {
            startActivityForResult(intent, REQUEST_GAME_FOLDER);
        } catch (android.content.ActivityNotFoundException exception) {
            Toast.makeText(this, "No se encontró un selector de carpetas.", Toast.LENGTH_LONG).show();
        }
    }

    private void openBiosPicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        try {
            startActivityForResult(intent, REQUEST_BIOS);
        } catch (android.content.ActivityNotFoundException exception) {
            Toast.makeText(this, "No se encontró un selector de archivos.", Toast.LENGTH_LONG).show();
        }
    }

    private void openConfigPicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        try {
            startActivityForResult(intent, REQUEST_CONFIG);
        } catch (android.content.ActivityNotFoundException exception) {
            Toast.makeText(this, "No se encontró un selector de archivos.", Toast.LENGTH_LONG).show();
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (resultCode != RESULT_OK || data == null || data.getData() == null) {
            return;
        }

        Uri uri = data.getData();
        if (requestCode == REQUEST_CUE) {
            selectCue(uri, data);
        } else if (requestCode == REQUEST_GAME_FOLDER) {
            selectFolder(uri, data);
        } else if (requestCode == REQUEST_BIOS) {
            importBios(uri);
        } else if (requestCode == REQUEST_CONFIG) {
            importExternalConfig(uri);
        }
    }

    private void importExternalConfig(Uri uri) {
        String name = getDisplayName(uri);
        if (name == null || !name.toLowerCase(java.util.Locale.ROOT).endsWith(".cfg")) {
            Toast.makeText(this, "Selecciona un archivo con extensión .cfg.", Toast.LENGTH_LONG).show();
            return;
        }

        File configDirectory = new File(getFilesDir(), "configs");
        File temporary = new File(configDirectory, "external-mednafen.cfg.tmp");
        File destination = getExternalConfigFile();
        try {
            if (!configDirectory.isDirectory() && !configDirectory.mkdirs()) {
                throw new java.io.IOException("No se pudo crear la carpeta de configuración.");
            }
            try (InputStream input = getContentResolver().openInputStream(uri);
                 FileOutputStream output = new FileOutputStream(temporary, false)) {
                if (input == null) {
                    throw new java.io.IOException("Android no pudo abrir el archivo CFG.");
                }
                byte[] buffer = new byte[16384];
                int count;
                while ((count = input.read(buffer)) != -1) {
                    output.write(buffer, 0, count);
                }
            }
            if (temporary.length() == 0 || !temporary.renameTo(destination)) {
                throw new java.io.IOException("No se pudo importar el archivo CFG.");
            }
            getPreferences(MODE_PRIVATE).edit()
                    .putString(KEY_EXTERNAL_CONFIG_NAME, name)
                    .apply();
            selectedExternalConfig.setText("CFG: " + name);
            Toast.makeText(this, "CFG externo importado.", Toast.LENGTH_SHORT).show();
        } catch (java.io.IOException | SecurityException exception) {
            temporary.delete();
            Toast.makeText(this, "No se pudo importar el CFG: " + exception.getMessage(),
                    Toast.LENGTH_LONG).show();
        }
    }

    private File getExternalConfigFile() {
        return new File(new File(getFilesDir(), "configs"), "external-mednafen.cfg");
    }

    private void updateConfigDependentControls() {
        boolean useExternalConfig = externalConfigOption.isChecked();
        multitapOption.setEnabled(!useExternalConfig);
        netplayGameKey.setEnabled(!useExternalConfig);
        netplayHost.setEnabled(!useExternalConfig);
        netplayNick.setEnabled(!useExternalConfig);
        netplayPassword.setEnabled(!useExternalConfig);
        netplayOption.setText(useExternalConfig
                ? "Conectar online (usar datos del CFG)"
                : "Iniciar online");
    }

    private void selectCue(Uri uri, Intent data) {
        String name = getDisplayName(uri);
        if (name == null || !name.toLowerCase(java.util.Locale.ROOT).endsWith(".cue")) {
            Toast.makeText(this, "Selecciona un archivo con extensión .cue.", Toast.LENGTH_LONG).show();
            return;
        }
        if (!takePersistablePermission(uri, data)) {
            return;
        }

        getPreferences(MODE_PRIVATE).edit()
                .putString(KEY_CUE_URI, uri.toString())
                .putString(KEY_CUE_NAME, name)
                .apply();
        showSelection(name);
    }

    private void selectFolder(Uri uri, Intent data) {
        if (!takePersistablePermission(uri, data)) {
            return;
        }
        String name = DocumentsContract.getTreeDocumentId(uri);
        int separator = name.lastIndexOf(':');
        if (separator >= 0) {
            name = name.substring(separator + 1);
        }
        if (name.isEmpty()) {
            name = "Almacenamiento";
        }
        getPreferences(MODE_PRIVATE).edit()
                .putString(KEY_FOLDER_URI, uri.toString())
                .putString(KEY_FOLDER_NAME, name)
                .apply();
        selectedFolder.setText("Carpeta: " + name);
    }

    private boolean takePersistablePermission(Uri uri, Intent data) {
        try {
            int permission = data.getFlags() & Intent.FLAG_GRANT_READ_URI_PERMISSION;
            getContentResolver().takePersistableUriPermission(uri, permission);
            return true;
        } catch (SecurityException exception) {
            Toast.makeText(this, "Android no permitió conservar el acceso.", Toast.LENGTH_LONG).show();
            return false;
        }
    }

    private void importBios(Uri uri) {
        String name = getDisplayName(uri);
        if (name == null || !name.toLowerCase(java.util.Locale.ROOT).endsWith(".bin")) {
            Toast.makeText(this, "Selecciona la BIOS SCPH-5501 .bin de Norteamérica.", Toast.LENGTH_LONG).show();
            return;
        }

        File firmwareDirectory = new File(getFilesDir(), "firmware");
        File bios = new File(firmwareDirectory, "scph5501.bin");
        try {
            if (!firmwareDirectory.isDirectory() && !firmwareDirectory.mkdirs()) {
                throw new java.io.IOException("No se pudo crear la carpeta de firmware.");
            }
            try (InputStream input = getContentResolver().openInputStream(uri);
                 FileOutputStream output = new FileOutputStream(bios)) {
                if (input == null) {
                    throw new java.io.IOException("Android no pudo abrir el archivo BIOS.");
                }
                byte[] buffer = new byte[16384];
                int count;
                while ((count = input.read(buffer)) != -1) {
                    output.write(buffer, 0, count);
                }
            }
            if (bios.length() != 524288) {
                bios.delete();
                throw new java.io.IOException("La BIOS de PS1 debe tener exactamente 512 KiB.");
            }
            updateBiosStatus();
            Toast.makeText(this, "BIOS importada.", Toast.LENGTH_SHORT).show();
        } catch (java.io.IOException exception) {
            Toast.makeText(this, exception.getMessage(), Toast.LENGTH_LONG).show();
        }
    }

    private void startGame() {
        SharedPreferences preferences = getPreferences(MODE_PRIVATE);
        String cueString = preferences.getString(KEY_CUE_URI, null);
        String folderString = preferences.getString(KEY_FOLDER_URI, null);
        if (cueString == null || folderString == null) {
            Toast.makeText(this, "Selecciona el archivo CUE y la carpeta del juego.", Toast.LENGTH_LONG).show();
            return;
        }

        String gameKey = netplayGameKey.getText().toString();
        String host = netplayHost.getText().toString().trim();
        String nick = netplayNick.getText().toString();
        String password = netplayPassword.getText().toString();
        boolean connectOnline = netplayOption.isChecked();
        boolean useExternalConfig = externalConfigOption.isChecked();
        int audioDelayMs = 0;
        if (!disableAudioOption.isChecked()) {
            String audioDelayText = audioDelayInput.getText().toString().trim();
            try {
                audioDelayMs = audioDelayText.isEmpty() ? 0 : Integer.parseInt(audioDelayText);
            } catch (NumberFormatException exception) {
                Toast.makeText(this, "El retraso del audio debe ser un número entre 0 y 10000 ms.",
                        Toast.LENGTH_LONG).show();
                return;
            }
            if (audioDelayMs < 0 || audioDelayMs > 10000) {
                Toast.makeText(this, "El retraso del audio debe estar entre 0 y 10000 ms.",
                        Toast.LENGTH_LONG).show();
                return;
            }
        }
        File externalConfig = getExternalConfigFile();
        if (useExternalConfig && (!externalConfig.isFile() || externalConfig.length() == 0)) {
            Toast.makeText(this, "Selecciona un archivo CFG externo válido.", Toast.LENGTH_LONG).show();
            return;
        }
        if (connectOnline && !useExternalConfig && host.isEmpty()) {
            Toast.makeText(this, "Escribe el servidor para iniciar online.", Toast.LENGTH_LONG).show();
            return;
        }
        preferences.edit()
                .putString(KEY_NETPLAY_GAMEKEY, gameKey)
                .putString(KEY_NETPLAY_HOST, host)
                .putString(KEY_NETPLAY_NICK, nick)
                .putString(KEY_NETPLAY_PASSWORD, password)
                .putString(KEY_AUDIO_DELAY_MS, audioDelayInput.getText().toString().trim())
                .apply();

        File importedGame = new File(getFilesDir(), "games/current");
        try {
            deleteContents(importedGame);
            if (!importedGame.isDirectory() && !importedGame.mkdirs()) {
                throw new java.io.IOException("No se pudo crear la carpeta del juego.");
            }
            Uri treeUri = Uri.parse(folderString);
            String cueDocumentId = DocumentsContract.getDocumentId(Uri.parse(cueString));
            String cuePath = copyDocumentTree(treeUri,
                    DocumentsContract.getTreeDocumentId(treeUri), importedGame, cueDocumentId);
            if (cuePath == null) {
                throw new java.io.IOException("El CUE seleccionado no está dentro de la carpeta elegida.");
            }

            File localCue = new File(importedGame, cuePath);
            if (!localCue.isFile()) {
                throw new java.io.IOException("No se pudo importar el archivo CUE.");
            }

            Intent intent = new Intent(this, MednafenSDLActivity.class);
            intent.putExtra(MednafenSDLActivity.EXTRA_GAME_PATH, localCue.getAbsolutePath());
            intent.putExtra(MednafenSDLActivity.EXTRA_MULTITAP, multitapOption.isChecked());
            intent.putExtra(MednafenSDLActivity.EXTRA_DISABLE_AUDIO, disableAudioOption.isChecked());
            intent.putExtra(MednafenSDLActivity.EXTRA_AUDIO_DELAY_MS, audioDelayMs);
            intent.putExtra(MednafenSDLActivity.EXTRA_NETPLAY_GAMEKEY, gameKey);
            intent.putExtra(MednafenSDLActivity.EXTRA_NETPLAY_HOST, host);
            intent.putExtra(MednafenSDLActivity.EXTRA_NETPLAY_NICK, nick);
            intent.putExtra(MednafenSDLActivity.EXTRA_NETPLAY_PASSWORD, password);
            intent.putExtra(MednafenSDLActivity.EXTRA_NETPLAY_CONNECT, connectOnline);
            intent.putExtra(MednafenSDLActivity.EXTRA_EXTERNAL_CONFIG_PATH,
                    useExternalConfig ? externalConfig.getAbsolutePath() : "");
            startActivity(intent);
        } catch (Exception exception) {
            Toast.makeText(this, "No se pudo preparar el juego: " + exception.getMessage(),
                    Toast.LENGTH_LONG).show();
        }
    }

    private String copyDocumentTree(Uri treeUri, String documentId, File destination,
                                    String cueDocumentId) throws java.io.IOException {
        Uri childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, documentId);
        String cuePath = null;
        String[] columns = {
                DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_MIME_TYPE
        };
        try (Cursor cursor = getContentResolver().query(childrenUri, columns, null, null, null)) {
            if (cursor == null) {
                throw new java.io.IOException("El proveedor no permitió leer la carpeta.");
            }
            int idColumn = cursor.getColumnIndexOrThrow(DocumentsContract.Document.COLUMN_DOCUMENT_ID);
            int nameColumn = cursor.getColumnIndexOrThrow(DocumentsContract.Document.COLUMN_DISPLAY_NAME);
            int typeColumn = cursor.getColumnIndexOrThrow(DocumentsContract.Document.COLUMN_MIME_TYPE);
            while (cursor.moveToNext()) {
                String childId = cursor.getString(idColumn);
                String childName = safeFileName(cursor.getString(nameColumn));
                String mimeType = cursor.getString(typeColumn);
                File child = new File(destination, childName);
                if (DocumentsContract.Document.MIME_TYPE_DIR.equals(mimeType)) {
                    if (!child.isDirectory() && !child.mkdirs()) {
                        throw new java.io.IOException("No se pudo crear una subcarpeta del juego.");
                    }
                    String childCuePath = copyDocumentTree(treeUri, childId, child, cueDocumentId);
                    if (childCuePath != null) {
                        cuePath = childName + File.separator + childCuePath;
                    }
                } else {
                    Uri childUri = DocumentsContract.buildDocumentUriUsingTree(treeUri, childId);
                    copyFile(childUri, child);
                    if (childId.equals(cueDocumentId)) {
                        cuePath = childName;
                    }
                }
            }
        }
        return cuePath;
    }

    private void copyFile(Uri source, File destination) throws java.io.IOException {
        try (InputStream input = getContentResolver().openInputStream(source);
             FileOutputStream output = new FileOutputStream(destination)) {
            if (input == null) {
                throw new java.io.IOException("Android no pudo leer un archivo del juego.");
            }
            byte[] buffer = new byte[16384];
            int count;
            while ((count = input.read(buffer)) != -1) {
                output.write(buffer, 0, count);
            }
        }
    }

    private String safeFileName(String name) throws java.io.IOException {
        if (name == null || name.isEmpty() || ".".equals(name) || "..".equals(name) ||
                name.indexOf('/') >= 0 || name.indexOf('\\') >= 0) {
            throw new java.io.IOException("La carpeta contiene un nombre de archivo no válido.");
        }
        return name;
    }

    private void deleteContents(File directory) throws java.io.IOException {
        if (!directory.exists()) {
            return;
        }
        File[] children = directory.listFiles();
        if (children == null) {
            throw new java.io.IOException("No se pudo preparar el almacenamiento del juego.");
        }
        for (File child : children) {
            if (child.isDirectory()) {
                deleteContents(child);
            }
            if (!child.delete()) {
                throw new java.io.IOException("No se pudo reemplazar una importación anterior.");
            }
        }
    }

    private String getDisplayName(Uri uri) {
        try (Cursor cursor = getContentResolver().query(uri, null, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                int nameColumn = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                if (nameColumn >= 0) {
                    return cursor.getString(nameColumn);
                }
            }
        } catch (SecurityException exception) {
            Toast.makeText(this, "No se pudo leer el nombre del archivo.", Toast.LENGTH_LONG).show();
            return null;
        }
        Toast.makeText(this, "El selector no proporcionó el nombre del archivo.", Toast.LENGTH_LONG).show();
        return null;
    }

    private void restoreSelection() {
        SharedPreferences preferences = getPreferences(MODE_PRIVATE);
        String cueName = preferences.getString(KEY_CUE_NAME, null);
        String folderName = preferences.getString(KEY_FOLDER_NAME, null);
        selectedCue.setText(cueName == null ? "No hay ningún juego seleccionado." : "Archivo: " + cueName);
        selectedFolder.setText(folderName == null ? "No hay carpeta seleccionada." : "Carpeta: " + folderName);
        String configName = preferences.getString(KEY_EXTERNAL_CONFIG_NAME, null);
        selectedExternalConfig.setText(configName == null
                ? "No hay ningún CFG externo seleccionado."
                : "CFG: " + configName);
        netplayGameKey.setText(preferences.getString(KEY_NETPLAY_GAMEKEY, DEFAULT_NETPLAY_GAMEKEY));
        netplayHost.setText(preferences.getString(KEY_NETPLAY_HOST, DEFAULT_NETPLAY_HOST));
        netplayNick.setText(preferences.getString(KEY_NETPLAY_NICK, DEFAULT_NETPLAY_NICK));
        netplayPassword.setText(preferences.getString(KEY_NETPLAY_PASSWORD, ""));
        audioDelayInput.setText(preferences.getString(KEY_AUDIO_DELAY_MS, "0"));
    }

    private void migrateDefaults() {
        SharedPreferences preferences = getPreferences(MODE_PRIVATE);
        if (preferences.getInt(KEY_DEFAULTS_VERSION, 0) >= CURRENT_DEFAULTS_VERSION) {
            return;
        }

        SharedPreferences.Editor editor = preferences.edit();
        String gameKey = preferences.getString(KEY_NETPLAY_GAMEKEY, null);
        String host = preferences.getString(KEY_NETPLAY_HOST, null);
        String nick = preferences.getString(KEY_NETPLAY_NICK, null);
        if (gameKey == null || gameKey.isEmpty()) {
            editor.putString(KEY_NETPLAY_GAMEKEY, DEFAULT_NETPLAY_GAMEKEY);
        }
        if (host == null || PREVIOUS_DEFAULT_NETPLAY_HOST.equals(host)) {
            editor.putString(KEY_NETPLAY_HOST, DEFAULT_NETPLAY_HOST);
        }
        if (nick == null || nick.isEmpty()) {
            editor.putString(KEY_NETPLAY_NICK, DEFAULT_NETPLAY_NICK);
        }
        if (!preferences.contains(KEY_NETPLAY_PASSWORD)) {
            editor.putString(KEY_NETPLAY_PASSWORD, "");
        }
        if (!preferences.contains(KEY_MULTITAP)) {
            editor.putBoolean(KEY_MULTITAP, true);
        }
        if (!preferences.contains(KEY_NETPLAY_CONNECT)) {
            editor.putBoolean(KEY_NETPLAY_CONNECT, true);
        }
        editor.putInt(KEY_DEFAULTS_VERSION, CURRENT_DEFAULTS_VERSION);
        editor.apply();
    }

    private void showSelection(String name) {
        selectedCue.setText("Archivo: " + name);
    }

    private void updateBiosStatus() {
        File bios = new File(getFilesDir(), "firmware/scph5501.bin");
        biosStatus.setText(bios.isFile() && bios.length() == 524288
                ? "BIOS SCPH-5501 importada."
                : "Requerida BIOS SCPH-5501 de 512 KiB.");
    }

    private LinearLayout.LayoutParams matchWrap() {
        return new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
    }

    private EditText createTextInput(String hint, int inputType) {
        EditText input = new EditText(this);
        input.setSingleLine(true);
        input.setTextColor(Color.WHITE);
        input.setHintTextColor(Color.LTGRAY);
        input.setHint(hint);
        input.setInputType(inputType);
        return input;
    }

    private int dp(int value) {
        return (int) (value * getResources().getDisplayMetrics().density + 0.5f);
    }
}
