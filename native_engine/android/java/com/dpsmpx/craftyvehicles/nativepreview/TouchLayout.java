package com.dpsmpx.craftyvehicles.nativepreview;

// Preferences and fit policy are independent of Android widgets.
final class TouchLayout {
    static final int DEFAULT_SIZE=100,DEFAULT_OPACITY=85;
    final int size,opacity;
    final boolean mirrored;
    TouchLayout(int size,int opacity,boolean mirrored){
        this.size=Math.max(85,Math.min(150,size));
        this.opacity=Math.max(35,Math.min(100,opacity));
        this.mirrored=mirrored;
    }
    static TouchLayout defaults(){return new TouchLayout(DEFAULT_SIZE,DEFAULT_OPACITY,false);}
    int preferredWidth(int base){return Math.max(1,Math.round(base*size/100f));}
    int fitWidth(int available,int base,int gap){
        // Five primary controls. Keep the two banks disjoint even on
        // narrow surfaces; a landscape phone normally has ample width.
        return Math.max(1,Math.min(preferredWidth(base),available/5-2*gap));
    }
    int alpha(){return Math.round(opacity*255/100f);}
}
