// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
package de.michi71.tonewerk;

import android.os.Bundle;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.ImageButton;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.util.TypedValue;

import com.rmsl.juce.JuceActivity;

public class ToneWerkActivity extends JuceActivity
{
    static { System.loadLibrary ("juce_jni"); }

    private native void nativeShowAudioSettings();

    @Override
    public void onCreate (Bundle savedInstanceState)
    {
        super.onCreate (savedInstanceState);
        addSettingsButton();
    }

    // Send Escape to JUCE so the dialog's escapeKeyTriggersCloseButton closes it.
    @Override
    public void onBackPressed()
    {
        dispatchKeyEvent (new KeyEvent (KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_ESCAPE));
        dispatchKeyEvent (new KeyEvent (KeyEvent.ACTION_UP,   KeyEvent.KEYCODE_ESCAPE));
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
