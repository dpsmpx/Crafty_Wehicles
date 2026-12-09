package com.dpsmpx.craftyvehicles.nativepreview;

// Immutable snapshot. Brightness is personal, not part of a quality preset.
final class GraphicsSettings {
    static final int ECONOMY=0,BALANCED=1,BASE=2,HIGH=3,MAXIMUM=4,CUSTOM=5;
    static final int VEGETATION_OFF=0,VEGETATION_AUTO=1,VEGETATION_FULL=2;
    final int scale,brightness,msaa,vegetation;
    final boolean linear,material,coil,fxaa,texture,models;
    GraphicsSettings(int scale,boolean linear,boolean material,boolean coil){
        this(scale,linear,material,coil,false,false,100);
    }
    GraphicsSettings(int scale,boolean linear,boolean material,boolean coil,boolean fxaa,boolean texture,int brightness){
        this(scale,linear,material,coil,fxaa,texture,brightness,0);
    }
    GraphicsSettings(int scale,boolean linear,boolean material,boolean coil,boolean fxaa,boolean texture,int brightness,int msaa){
        this(scale,linear,material,coil,fxaa,texture,brightness,msaa,false);
    }
    GraphicsSettings(int scale,boolean linear,boolean material,boolean coil,boolean fxaa,boolean texture,int brightness,int msaa,boolean models){
        this(scale,linear,material,coil,fxaa,texture,brightness,msaa,models,VEGETATION_AUTO);
    }
    GraphicsSettings(int scale,boolean linear,boolean material,boolean coil,boolean fxaa,boolean texture,int brightness,int msaa,boolean models,int vegetation){
        this.models=models;this.vegetation=vegetation>=0&&vegetation<=2?vegetation:VEGETATION_AUTO;
        this.msaa=msaa==2||msaa==4?msaa:0;
        this.scale=Math.max(50,Math.min(100,scale));
        this.brightness=Math.max(80,Math.min(120,brightness));
        this.linear=linear;this.material=material;this.coil=coil;this.fxaa=fxaa;this.texture=texture;
    }
    static GraphicsSettings defaults(){return preset(BASE);}
    static GraphicsSettings preset(int index){
        switch(index){
            case ECONOMY:return new GraphicsSettings(50,true,false,false);
            case BALANCED:return new GraphicsSettings(75,true,false,false);
            case HIGH:return new GraphicsSettings(100,true,true,true);
            case MAXIMUM:return new GraphicsSettings(100,true,true,true,true,true,100,4);
            default:return new GraphicsSettings(100,true,false,false);
        }
    }
    int matchingPreset(){
        for(int i=ECONOMY;i<=MAXIMUM;i++){
            GraphicsSettings p=preset(i);
            if(scale==p.scale&&linear==p.linear&&material==p.material&&coil==p.coil&&fxaa==p.fxaa&&texture==p.texture&&msaa==p.msaa)return i;
        }
        return -1;
    }
}
