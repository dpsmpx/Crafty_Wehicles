package com.dpsmpx.craftyvehicles.nativepreview;

// Immutable snapshot: UI publishes once, GL thread reads once per frame.
final class GraphicsSettings {
    static final int ECONOMY=0,BALANCED=1,BASE=2,HIGH=3;
    final int scale;
    final boolean linear,material,coil;
    GraphicsSettings(int scale,boolean linear,boolean material,boolean coil){
        this.scale=Math.max(50,Math.min(100,scale));
        this.linear=linear;this.material=material;this.coil=coil;
    }
    static GraphicsSettings defaults(){return preset(BASE);}
    static GraphicsSettings preset(int index){
        switch(index){
            case ECONOMY:return new GraphicsSettings(50,true,false,false);
            case BALANCED:return new GraphicsSettings(75,true,false,false);
            case HIGH:return new GraphicsSettings(100,true,true,true);
            default:return new GraphicsSettings(100,true,false,false);
        }
    }
    int matchingPreset(){
        for(int i=ECONOMY;i<=HIGH;i++){
            GraphicsSettings p=preset(i);
            if(scale==p.scale&&linear==p.linear&&material==p.material&&coil==p.coil)return i;
        }
        return -1;
    }
}
