package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;
public final class ControlPlacementTest {
    static void check(boolean b,String label){if(!b)throw new AssertionError(label);}
    public static void main(String[] args){
        for(int[] size:new int[][]{{800,250},{640,200},{1091,330},{480,180}})for(boolean mirror:new boolean[]{false,true}){
            List<ControlPlacement.Box> slots=ControlPlacement.slots(size[0],size[1],56,3,mirror);
            check(slots.size()>=5,"primary controls fit");
            for(int i=0;i<slots.size();i++){ControlPlacement.Box a=slots.get(i);
                check(a.x>=0&&a.y>=0&&a.x+a.side<=size[0]&&a.y+a.side<=size[1],"safe bounds");
                for(int j=0;j<i;j++)check(!a.overlaps(slots.get(j)),"disjoint defaults");
            }
            check(mirror?slots.get(0).x>slots.get(4).x:slots.get(0).x<slots.get(4).x,"mirrored banks");
        }
        ControlPlacement.Position p=ControlPlacement.Position.from(200,100,800,250,56,false);
        ControlPlacement.Box box=p.box(800,250,56,false);
        check(Math.abs(box.x-200)<=1&&Math.abs(box.y-100)<=1,"normalized roundtrip");
        check(Math.abs(p.box(800,250,56,true).x+box.x-744)<=1,"mirror custom");
        check(ControlPlacement.Position.parse(p.encode()).encode().equals(p.encode()),"persistence");
        check(ControlPlacement.Position.parse("100:200").scale==100,"legacy position");
        check(ControlPlacement.Position.parse("100:200:130").scale==130,"individual size persistence");
        check(p.withScale(125).side(56,48,120)==70&&p.withScale(75).side(56,48,120)==48,"scale and touch target");
        check(ControlPlacement.Position.parse("100:200:151")==null,"reject invalid scale");
        check(ControlPlacement.baseSide(300,120,84,48,3,5)<84,"fit before hiding primary controls");
        check(ControlPlacement.Position.parse("-1:500")==null&&ControlPlacement.Position.parse("x:1")==null,"reject malformed");
        List<ControlPlacement.Box> slots=ControlPlacement.slots(800,250,56,3,false),used=new ArrayList<>();
        used.add(slots.get(0));check(!ControlPlacement.place(slots,used,0,new ControlPlacement.Position(0,10000),800,250,56,false).overlaps(used.get(0)),"fallback on collision");
        check(ControlPlacement.slots(20,20,56,3,false).isEmpty(),"tiny surface");
        for(boolean mirror:new boolean[]{false,true}){
            List<ControlPlacement.Position> many=new ArrayList<>(Collections.nCopies(64,null));
            ControlPlacement.Plan plan=ControlPlacement.plan(many,640,220,56,48,120,3,52,mirror);
            check(plan.rail&&plan.height==168&&plan.overflow>0&&plan.primaryFits(5),"dense layout keeps driving and reserves rail");
            ArrayList<ControlPlacement.Box> placed=new ArrayList<>();for(ControlPlacement.Box b:plan.boxes)if(b!=null){check(b.y+b.side<=plan.height&&ControlPlacement.free(b,placed),"rail disjoint");placed.add(b);}
            ControlPlacement.Plan sparse=ControlPlacement.plan(many.subList(0,5),640,220,56,48,120,3,52,mirror);
            check(!sparse.rail&&sparse.overflow==0,"no rail for normal vehicle");
            check(!ControlPlacement.plan(many,640,80,56,48,120,3,52,mirror).rail,"do not displace pedals on tiny display");
        }
        for(int[] screen:new int[][]{{640,150},{800,240},{1091,240},{480,100},{320,100}})for(boolean mirrored:new boolean[]{false,true}){
            List<ControlPlacement.Position> tools=new ArrayList<>(Collections.nCopies(14,null));
            ControlPlacement.Plan plan=ControlPlacement.editorPlan(tools,screen[0],screen[1],52,48,78,3,mirrored);
            List<ControlPlacement.Box> usedTools=new ArrayList<>();
            for(ControlPlacement.Box tool:plan.boxes)if(tool!=null){
                check(tool.x>=0&&tool.y>=0&&tool.x+tool.side<=screen[0]&&tool.y+tool.side<=screen[1],"editor safe bounds");
                check(ControlPlacement.free(tool,usedTools),"editor tool collision");usedTools.add(tool);
            }
            check(plan.boxes.size()==14&&usedTools.size()+plan.overflow==14&&!plan.rail,"all editor tools accounted for");
        }
        List<ControlPlacement.Position> oversized=new ArrayList<>(Collections.nCopies(5,new ControlPlacement.Position(5000,10000,150)));
        check(ControlPlacement.plan(oversized,260,55,84,48,120,3,52,false).primaryFits(5),"recover five pedals after oversized custom layout");
        // No systematic one-pixel drift after repeated layout saves.
        for(int[] screen:new int[][]{{320,100},{640,220},{1091,330},{2400,1080}})for(boolean mirror:new boolean[]{false,true}){
            int w=screen[0],h=screen[1],side=48;
            for(int x=0;x<=w-side;x+=7)for(int y=0;y<=h-side;y+=13){
                ControlPlacement.Box first=ControlPlacement.Position.from(x,y,w,h,side,mirror).box(w,h,side,mirror);
                check(first.x==x&&first.y==y,"exact normalized round trip");
            }
        }
        // Fixed seed for reproducibility; no device-performance claim.
        Random rng=new Random(11011);
        for(int n=0;n<200;n++){
            int w=320+rng.nextInt(1100),h=80+rng.nextInt(450);
            ArrayList<ControlPlacement.Position> custom=new ArrayList<>();
            for(int i=0;i<5+rng.nextInt(64);i++)custom.add(rng.nextBoolean()?null:new ControlPlacement.Position(rng.nextInt(10001),rng.nextInt(10001),75+rng.nextInt(76)));
            ControlPlacement.Plan plan=ControlPlacement.plan(custom,w,h,56,48,120,3,52,rng.nextBoolean());
            ArrayList<ControlPlacement.Box> randomUsed=new ArrayList<>();
            for(ControlPlacement.Box b:plan.boxes)if(b!=null){check(b.side>=48&&b.x>=0&&b.y>=0&&b.x+b.side<=w&&b.y+b.side<=plan.height,"random safe bounds");check(ControlPlacement.free(b,randomUsed),"random disjoint controls");randomUsed.add(b);}
            check(randomUsed.size()+plan.overflow==custom.size(),"no unaccounted controls");
        }
        System.out.println("Control placement passed");
    }
}
