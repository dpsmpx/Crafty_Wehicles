package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.Arrays;

// Immutable time-indexed camera path. Absolute scene coordinates, original
// microsecond timeline, no dependency on render cadence or physics.
final class ReplayCameraPath {
    static final int MAX_KEYS=32;
    static final ReplayCameraPath EMPTY=new ReplayCameraPath(new long[0],new double[0][]);
    private final long[] times;
    private final double[][] poses;
    private ReplayCameraPath(long[] times,double[][] poses){this.times=times;this.poses=poses;}
    int size(){return times.length;}
    long time(int index){return times[index];}
    static boolean valid(double[] pose){
        if(pose==null||pose.length!=7)return false;
        for(double v:pose)if(!Double.isFinite(v))return false;
        return Math.sqrt(pose[0]*pose[0]+pose[1]*pose[1]+pose[2]*pose[2])<=10000&&
            Math.abs(pose[3])<=3.142&&Math.abs(pose[4])<=1.451&&pose[5]>=2&&pose[5]<=80&&pose[6]>0.01&&pose[6]<3.13;
    }
    ReplayCameraPath put(long time,double[] pose,long duration){
        if(time<0||time>duration||duration>1800000000L||!valid(pose))throw new IllegalArgumentException("Camera key");
        int found=Arrays.binarySearch(times,time);
        if(found>=0){
            double[][] copy=poses.clone();copy[found]=pose.clone();
            return new ReplayCameraPath(times,copy);
        }
        if(size()>=MAX_KEYS)throw new IllegalArgumentException("Camera path full");
        int at=-found-1;long[] next=new long[size()+1];double[][] keys=new double[size()+1][];
        System.arraycopy(times,0,next,0,at);System.arraycopy(poses,0,keys,0,at);
        next[at]=time;keys[at]=pose.clone();
        System.arraycopy(times,at,next,at+1,size()-at);System.arraycopy(poses,at,keys,at+1,size()-at);
        return new ReplayCameraPath(next,keys);
    }
    ReplayCameraPath remove(int index){
        if(index<0||index>=size())return this;
        long[] next=new long[size()-1];double[][] keys=new double[size()-1][];
        System.arraycopy(times,0,next,0,index);System.arraycopy(poses,0,keys,0,index);
        System.arraycopy(times,index+1,next,index,size()-index-1);System.arraycopy(poses,index+1,keys,index,size()-index-1);
        return new ReplayCameraPath(next,keys);
    }
    double[] at(long time){
        if(size()==0)return null;
        int i=Arrays.binarySearch(times,time);
        if(i>=0)return poses[i].clone();
        int right=-i-1;
        if(right==0)return poses[0].clone();
        if(right==size())return poses[size()-1].clone();
        int left=right-1;
        double t=(double)(time-times[left])/(times[right]-times[left]);
        t=t*t*(3-2*t);
        double[] a=poses[left],b=poses[right],out=new double[7];
        for(int k=0;k<out.length;k++)out[k]=a[k]+(b[k]-a[k])*t;
        out[3]=Math.IEEEremainder(a[3]+Math.IEEEremainder(b[3]-a[3],2*Math.PI)*t,2*Math.PI);
        return out;
    }
}
