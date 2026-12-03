package com.dpsmpx.craftyvehicles.nativepreview;
final class RenderActual {
    final int width,height,scale,requestedSamples,samples,brightness;
    final boolean scaleFallback,msaaFallback,postFallback,fxaa,texture,swapAccepted;
    final double displayHz;
    private RenderActual(int[] n,double hz){
        width=n[0];height=n[1];scale=n[2];requestedSamples=n[3];samples=n[4];scaleFallback=n[5]!=0;msaaFallback=n[6]!=0;
        postFallback=n[7]!=0;fxaa=n[8]!=0;texture=n[9]!=0;brightness=n[10];displayHz=hz;swapAccepted=n[11]!=0;
    }
    static RenderActual parse(String raw){
        if(raw==null||raw.length()>180)return null;
        String[] f=raw.split("\t",-1);if(f.length!=13)return null;
        try{
            int[] n=new int[12];for(int i=0;i<11;i++)n[i]=Integer.parseInt(f[i]);n[11]=Integer.parseInt(f[12]);double hz=Double.parseDouble(f[11]);
            if(n[0]<1||n[0]>32768||n[1]<1||n[1]>32768||n[2]<50||n[2]>100||n[3]<0||n[3]>4||n[4]<0||n[4]>64||n[10]<0||n[10]>200||!Double.isFinite(hz)||hz<0||hz>1000)return null;
            for(int i=5;i<=9;i++)if(n[i]<0||n[i]>1)return null;
            if(n[11]<0||n[11]>1)return null;
            return new RenderActual(n,hz);
        }catch(NumberFormatException ex){return null;}
    }
    boolean fallback(){return scaleFallback||msaaFallback||postFallback;}
}
