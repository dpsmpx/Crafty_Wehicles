package com.dpsmpx.craftyvehicles.nativepreview;
import java.nio.*;
import java.util.Arrays;
public final class ReplayPcmTest {
    static void check(boolean b,String label){if(!b)throw new AssertionError(label);}
    static byte[] read(ReplayPcm pcm,int chunk){
        ByteBuffer b=ByteBuffer.allocate((int)pcm.frames()*4);
        while(pcm.position()<pcm.frames())check(pcm.write(b,chunk)>0,"progress");
        return b.array();
    }
    static boolean audible(byte[] data,int from,int to){
        for(int i=from*4;i<to*4;i++)if(data[i]!=0)return true;return false;
    }
    public static void main(String[] args){
        long motor=70L<<8;
        long[] track={0,motor|1,50000,motor|2,300000,0};
        ReplayPcm one=new ReplayPcm(track,25000,400000);
        byte[] all=read(one,1024);
        check(Arrays.equals(all,read(new ReplayPcm(track,25000,400000),137)),"chunk independent synthesis");
        check(one.frames()==18000&&one.pts()==375000,"exact clip time");
        check(audible(all,0,1000)&&!audible(all,13500,18000),"fresh engine and silent tail");
        byte[] cue=read(new ReplayPcm(new long[]{0,1,100000,0},50000,150000),1024);
        check(!audible(cue,0,4800),"no historical event on clip start");
        byte[] event=read(new ReplayPcm(new long[]{50000,2},0,150000),1024);
        check(!audible(event,0,2400)&&audible(event,2401,4800),"no premature event");
        long remote=128|(100L<<15)|(100L<<22);
        ByteBuffer stereo=ByteBuffer.wrap(read(new ReplayPcm(new long[]{0,remote},0,100000),1024)).order(ByteOrder.LITTLE_ENDIAN);
        boolean right=false;
        while(stereo.hasRemaining()){check(stereo.getShort()==0,"remote pan left silence");right|=stereo.getShort()!=0;}
        check(right,"remote pan right sound");
        try{new ReplayPcm(new long[]{0,0,0,0},0,1);throw new AssertionError("duplicate time");}catch(IllegalArgumentException expected){}
    }
}
