package com.dpsmpx.craftyvehicles.nativepreview;
public final class ReplayCameraPathTest {
    static void check(boolean b,String label){if(!b)throw new AssertionError(label);}
    static boolean near(double a,double b){return Math.abs(a-b)<0.000001;}
    public static void main(String[] args){
        double[] a={0,2,0,3,0.2,10,1},b={8,4,0,-3,0.4,20,1.2};
        ReplayCameraPath path=ReplayCameraPath.EMPTY.put(1000000,b,2000000).put(0,a,2000000);
        a[0]=100;
        check(path.size()==2&&path.time(0)==0&&path.at(0)[0]==0&&path.at(2000000)[0]==8,"sorted immutable endpoints");
        double[] mid=path.at(500000);
        check(near(mid[0],4)&&near(mid[5],15)&&near(Math.abs(mid[3]),Math.PI),"shortest yaw midpoint");
        check(near(path.at(250000)[0],1.25),"smoothstep");
        mid[0]=99;check(near(path.at(500000)[0],4),"defensive output");
        ReplayCameraPath edited=path.put(0,b,2000000);
        check(edited.size()==2&&edited.at(0)[0]==8&&path.at(0)[0]==0,"replace without changing snapshot");
        check(path.remove(0).at(0)[0]==8&&path.remove(1).size()==1,"remove key");
        check(ReplayCameraPath.EMPTY.at(0)==null,"recorded camera fallback");
        try{path.put(1,new double[]{0,0,0,0,0,81,1},2);throw new AssertionError("distance");}catch(IllegalArgumentException expected){}
        try{path.put(3,b,2);throw new AssertionError("time");}catch(IllegalArgumentException expected){}
        ReplayCameraPath full=ReplayCameraPath.EMPTY;
        for(int i=0;i<ReplayCameraPath.MAX_KEYS;i++)full=full.put(i,b,100);
        try{full.put(99,b,100);throw new AssertionError("capacity");}catch(IllegalArgumentException expected){}
        ReplayVideoPlan plan=new ReplayVideoPlan(0,1,0,0,1000000,2000000,false,ReplayVideoPlan.AVC,0,100,false,false,false,false,false,path);
        check(near(plan.cameraPath.at(plan.sceneTime(15))[0],4),"offline and preview use same timeline");
    }
}
