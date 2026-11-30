package org.libsdl.app;

import android.os.Bundle;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.RelativeLayout;

public class MednafenSDLActivity extends SDLActivity {
    public static final String EXTRA_GAME_PATH = "org.mednafen.psx.GAME_PATH";
    public static final String EXTRA_MULTITAP = "org.mednafen.psx.MULTITAP";
    public static final String EXTRA_DISABLE_AUDIO = "org.mednafen.psx.DISABLE_AUDIO";
    public static final String EXTRA_NETPLAY_GAMEKEY = "org.mednafen.psx.NETPLAY_GAMEKEY";
    public static final String EXTRA_NETPLAY_HOST = "org.mednafen.psx.NETPLAY_HOST";
    public static final String EXTRA_NETPLAY_NICK = "org.mednafen.psx.NETPLAY_NICK";
    public static final String EXTRA_NETPLAY_PASSWORD = "org.mednafen.psx.NETPLAY_PASSWORD";
    public static final String EXTRA_NETPLAY_CONNECT = "org.mednafen.psx.NETPLAY_CONNECT";
    public static final String EXTRA_EXTERNAL_CONFIG_PATH = "org.mednafen.psx.EXTERNAL_CONFIG_PATH";

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        View contentView = SDLActivity.getContentView();
        if (!(contentView instanceof ViewGroup)) {
            return;
        }

        Button openKeyboard = new Button(this);
        openKeyboard.setId(View.generateViewId());
        openKeyboard.setText("Abrir teclado");
        openKeyboard.setOnClickListener(view -> {
            SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_T);
            SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_T);
        });

        Button configureController = new Button(this);
        configureController.setId(View.generateViewId());
        configureController.setText("Configurar mando");
        configureController.setOnClickListener(view -> startControllerMapping());

        Button exitGame = new Button(this);
        exitGame.setText("Salir");
        exitGame.setOnClickListener(view -> SDLActivity.nativeSendQuit());

        RelativeLayout.LayoutParams keyboardParams = new RelativeLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
        keyboardParams.addRule(RelativeLayout.ALIGN_PARENT_TOP);
        keyboardParams.addRule(RelativeLayout.ALIGN_PARENT_RIGHT);
        int margin = dp(12);
        keyboardParams.setMargins(margin, margin, margin, margin);
        ViewGroup layout = (ViewGroup) contentView;
        layout.addView(openKeyboard, keyboardParams);

        RelativeLayout.LayoutParams controllerParams = new RelativeLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
        controllerParams.addRule(RelativeLayout.ALIGN_PARENT_RIGHT);
        controllerParams.addRule(RelativeLayout.BELOW, openKeyboard.getId());
        controllerParams.setMargins(margin, 0, margin, margin);
        layout.addView(configureController, controllerParams);

        RelativeLayout.LayoutParams exitParams = new RelativeLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
        exitParams.addRule(RelativeLayout.ALIGN_PARENT_RIGHT);
        exitParams.addRule(RelativeLayout.BELOW, configureController.getId());
        exitParams.setMargins(margin, 0, margin, margin);
        layout.addView(exitGame, exitParams);
    }

    @Override
    protected String[] getArguments() {
        String gamePath = getIntent().getStringExtra(EXTRA_GAME_PATH);
        if (gamePath == null) {
            return new String[0];
        }

        String[] arguments = {
                gamePath,
                getIntent().getBooleanExtra(EXTRA_MULTITAP, false) ? "1" : "0",
                getStringExtraOrEmpty(EXTRA_NETPLAY_HOST),
                getStringExtraOrEmpty(EXTRA_NETPLAY_GAMEKEY),
                getStringExtraOrEmpty(EXTRA_NETPLAY_NICK),
                getStringExtraOrEmpty(EXTRA_NETPLAY_PASSWORD)
        };
        String externalConfigPath = getStringExtraOrEmpty(EXTRA_EXTERNAL_CONFIG_PATH);
        boolean connectOnline = getIntent().getBooleanExtra(EXTRA_NETPLAY_CONNECT, false);
        boolean disableAudio = getIntent().getBooleanExtra(EXTRA_DISABLE_AUDIO, false);
        if (externalConfigPath.isEmpty() && !connectOnline && !disableAudio) {
            return arguments;
        }

        String[] extendedArguments = new String[] {
                arguments[0], arguments[1], arguments[2], arguments[3],
                arguments[4], arguments[5], connectOnline ? "connect" : "",
                externalConfigPath, disableAudio ? "no-audio" : ""
        };
        return extendedArguments;
    }

    private String getStringExtraOrEmpty(String name) {
        String value = getIntent().getStringExtra(name);
        return value == null ? "" : value;
    }

    private int dp(int value) {
        return (int) (value * getResources().getDisplayMetrics().density + 0.5f);
    }

    private void startControllerMapping() {
        SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_ALT_LEFT);
        SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_SHIFT_LEFT);
        SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_1);
        SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_1);
        SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_SHIFT_LEFT);
        SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_ALT_LEFT);
    }
}
