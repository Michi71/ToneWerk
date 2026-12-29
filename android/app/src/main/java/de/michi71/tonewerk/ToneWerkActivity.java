// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
package de.michi71.tonewerk;

import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.ImageButton;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.util.TypedValue;

import com.rmsl.juce.JuceActivity;
import com.rmsl.juce.JuceMidiSupport;

public class ToneWerkActivity extends JuceActivity
{
    static { System.loadLibrary ("juce_jni"); }

    private native void nativeShowAudioSettings();

    @Override
    public void onCreate (Bundle savedInstanceState)
    {
        super.onCreate (savedInstanceState);
        addSettingsButton();
        reconnectBleMidi();
    }

    @Override
    public void onPause()
    {
        super.onPause();
        saveBleMidiAddresses();
    }

    // Send Escape to JUCE so the dialog's escapeKeyTriggersCloseButton closes it.
    @Override
    public void onBackPressed()
    {
        dispatchKeyEvent (new KeyEvent (KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_ESCAPE));
        dispatchKeyEvent (new KeyEvent (KeyEvent.ACTION_UP,   KeyEvent.KEYCODE_ESCAPE));
    }

    // Reconnect previously used BLE MIDI devices on startup.
    // Saves paired device addresses in SharedPreferences; on launch starts a
    // short BLE scan and auto-connects any device whose address was saved.
    private void reconnectBleMidi()
    {
        new Handler (Looper.getMainLooper()).postDelayed (() -> {
            try {
                JuceMidiSupport.BluetoothMidiManager mgr =
                    JuceMidiSupport.getAndroidBluetoothManager (this);
                if (mgr == null) return;

                android.content.SharedPreferences prefs =
                    getSharedPreferences ("ToneWerk", MODE_PRIVATE);
                java.util.Set<String> saved =
                    prefs.getStringSet ("bleMidiAddresses", new java.util.HashSet<>());
                if (saved.isEmpty()) return;

                // Start scan so devices become visible, then pair the saved ones
                mgr.startStopScan (true);

                new Handler (Looper.getMainLooper()).postDelayed (() -> {
                    for (String addr : saved)
                        mgr.pairBluetoothMidiDevice (addr);
                    mgr.startStopScan (false);
                }, 3000);

            } catch (Exception e) {
                android.util.Log.w ("ToneWerk", "BLE MIDI reconnect failed: " + e.getMessage());
            }
        }, 2000);
    }

    // Call this from the settings button's dismiss handler to save the currently
    // connected BLE MIDI device addresses for the next startup reconnect.
    private void saveBleMidiAddresses()
    {
        try {
            JuceMidiSupport.BluetoothMidiManager mgr =
                JuceMidiSupport.getAndroidBluetoothManager (this);
            if (mgr == null) return;

            java.util.List<String> addresses = mgr.getMidiBluetoothAddresses();
            if (addresses == null) return;

            // Only save addresses that are actually connected (status != 0)
            java.util.Set<String> connected = new java.util.HashSet<>();
            for (String addr : addresses)
                if (mgr.getBluetoothDeviceStatus (addr) != 0)
                    connected.add (addr);

            getSharedPreferences ("ToneWerk", MODE_PRIVATE)
                .edit()
                .putStringSet ("bleMidiAddresses", connected)
                .apply();
        } catch (Exception e) {
            android.util.Log.w ("ToneWerk", "BLE MIDI save failed: " + e.getMessage());
        }
    }

    private void addSettingsButton()
    {
        // Post after JUCE has set up its content view
        getWindow().getDecorView().post (() -> {
            FrameLayout decor = (FrameLayout) getWindow().getDecorView();

            ImageButton btn = new ImageButton (this);
            btn.setImageResource (android.R.drawable.ic_menu_preferences);
            btn.setContentDescription ("Audio settings");

            // Semi-transparent dark pill
            GradientDrawable bg = new GradientDrawable();
            bg.setShape (GradientDrawable.OVAL);
            bg.setColor (Color.argb (180, 30, 30, 30));
            btn.setBackground (bg);

            int sizePx = (int) TypedValue.applyDimension (
                TypedValue.COMPLEX_UNIT_DIP, 48,
                getResources().getDisplayMetrics());
            int marginPx = (int) TypedValue.applyDimension (
                TypedValue.COMPLEX_UNIT_DIP, 16,
                getResources().getDisplayMetrics());

            FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams (sizePx, sizePx);
            lp.gravity = Gravity.TOP | Gravity.END;
            lp.topMargin  = marginPx;
            lp.rightMargin = marginPx;

            btn.setLayoutParams (lp);
            btn.setOnClickListener (v -> nativeShowAudioSettings());

            decor.addView (btn);
        });
    }
}
