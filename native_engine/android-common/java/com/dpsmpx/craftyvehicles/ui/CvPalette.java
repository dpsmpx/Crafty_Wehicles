package com.dpsmpx.craftyvehicles.ui;

// Shared product tokens; gameplay material colors are independent.
public final class CvPalette {
    private CvPalette(){}
    public static final int BACKGROUND=0xff101b24,PANEL=0xff20313e,RAISED=0xff2c414f,TEXT=0xfff1f5f8,MUTED=0xffb5c5ce;
    public static final int BORDER=0xff617c8b,ACCENT=0xff58a6f0,ACTIVE=0xff38596a,DANGER=0xff8b3939,DISABLED=0xff37444e;
    public static final int SUCCESS=0xff69c99a,WARNING=0xffe8c06a,ERROR=0xffff8181;
    public static final int TOUCH_DP=48,PRIMARY_DP=56,RADIUS_DP=10,GAP_DP=8;
    private static double linear(int value){double v=value/255.0;return v<=0.04045?v/12.92:Math.pow((v+0.055)/1.055,2.4);}
    private static double luminance(int color){return 0.2126*linear((color>>>16)&255)+0.7152*linear((color>>>8)&255)+0.0722*linear(color&255);}
    public static double contrast(int a,int b){double x=luminance(a),y=luminance(b);return (Math.max(x,y)+0.05)/(Math.min(x,y)+0.05);}
}
