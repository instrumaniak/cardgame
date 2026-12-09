package com.dropvolunteer.cardgame;

public class NativeLoader extends android.app.NativeActivity {
    static { System.loadLibrary("main"); }
}
