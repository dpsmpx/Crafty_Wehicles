package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.Arrays;
import java.util.Collections;
import java.util.List;

// Presentation capabilities only. The native workbench is authoritative.
final class EditorUiState {
    static final int EDIT=1,MAP=2,PREVIEW=4,VALID=8,SELECTION=16,BEAM=32,PART=64,UNDO=128,REDO=256,GROUP=512,PRECISE=1024;
    enum Action {PARTS,TOOLS,SELECTION,WORKSPACE,MAP_TOOLS,MAP_STUDIO,ERASE,UNDO,REDO,CONFIRM,CANCEL}
    static List<Action> toolbar(int state){
        if(!has(state,EDIT))return Collections.emptyList();
        if(has(state,MAP)){
            if(has(state,PREVIEW))return Arrays.asList(Action.CONFIRM,Action.CANCEL,Action.MAP_TOOLS,Action.MAP_STUDIO);
            return Arrays.asList(Action.MAP_TOOLS,Action.MAP_STUDIO,Action.ERASE,Action.UNDO,Action.REDO);
        }
        if(has(state,PREVIEW))return Arrays.asList(Action.CONFIRM,Action.CANCEL,Action.TOOLS,Action.UNDO,Action.REDO);
        return Arrays.asList(Action.PARTS,Action.TOOLS,Action.SELECTION,Action.WORKSPACE,Action.UNDO,Action.REDO);
    }
    static boolean has(int state,int flag){return (state&flag)!=0;}
    // Native table order is authoritative, not Java's enumeration order.
    static final class Orientations {
        private final int[][] bases;
        private Orientations(int[][] bases){this.bases=bases;}
        int[] basis(int index){return bases[index].clone();}
        static Orientations parse(String raw){
            if(raw==null||raw.length()>2048)return null;
            String[] lines=raw.split("\\n",-1);if(lines.length!=24)return null;
            int[][] rows=new int[24][9];
            try{
                for(int i=0;i<24;i++){
                    String[] values=lines[i].split("\\t",-1);if(values.length!=9)return null;
                    for(int j=0;j<9;j++){rows[i][j]=Integer.parseInt(values[j]);if(Math.abs(rows[i][j])>1)return null;}
                    int[] a=rows[i];
                    for(int j=0;j<9;j+=3)if(a[j]*a[j]+a[j+1]*a[j+1]+a[j+2]*a[j+2]!=1)return null;
                    if(a[1]*a[5]-a[2]*a[4]!=a[6]||a[2]*a[3]-a[0]*a[5]!=a[7]||a[0]*a[4]-a[1]*a[3]!=a[8])return null;
                    for(int j=0;j<i;j++)if(Arrays.equals(rows[j],a))return null;
                }
            }catch(NumberFormatException ex){return null;}
            if(!Arrays.equals(rows[0],new int[]{1,0,0,0,1,0,0,0,1}))return null;
            return new Orientations(rows);
        }
        int turn(int index,int axis,int direction){
            if(index<0||index>=24||axis<0||axis>2||(direction!=1&&direction!=-1))throw new IllegalArgumentException("Invalid orientation turn");
            int[] a=basis(index);
            for(int k=0;k<9;k+=3){
                int x=a[k],y=a[k+1],z=a[k+2];
                if(axis==0){a[k+1]=-direction*z;a[k+2]=direction*y;}
                else if(axis==1){a[k]=direction*z;a[k+2]=-direction*x;}
                else{a[k]=-direction*y;a[k+1]=direction*x;}
            }
            for(int i=0;i<24;i++)if(Arrays.equals(a,bases[i]))return i;
            throw new IllegalStateException("Missing orientation");
        }
    }
    static boolean transformCoordinates(int mode,int x,int y,int z){
        if(mode==2)return x>=-16&&x<=16&&y>=0&&y<=16&&z>=-16&&z<=16;
        return (mode==0||mode==1)&&x>=-32&&x<=32&&y>=-16&&y<=16&&z>=-32&&z<=32;
    }
    static final class MapHud {
        private static final String[] TOOLS={"select","crate","container","plank","barrel","platform","lift","shuttle","target","goal","spawn","bridge","paint","raise","lower","level"};
        private static final String[] TOOL_NAMES={"Select","Crate","Container","Plank","Barrel","Static platform","Moving lift","Moving shuttle","Training target","Checkpoint","Vehicle spawn","Bridge","Surface brush","Raise terrain","Lower terrain","Level terrain"};
        private static final String[] KINDS={"none","crate","container","plank","barrel","platform","target","moving","bridge","goal"};
        private static final String[] KIND_NAMES={"None","Crate","Container","Plank","Barrel","Platform","Training target","Moving platform","Bridge","Checkpoint"};
        final String tool,kind;final boolean grid;
        final int stage,id,objects,bridges,goals,material,radius;
        final double x,y,z,step,level;
        MapHud(String tool,String kind,boolean grid,int stage,int id,int objects,int bridges,int goals,int material,int radius,double x,double y,double z,double step,double level){
            this.tool=tool;this.kind=kind;this.grid=grid;this.stage=stage;this.id=id;this.objects=objects;this.bridges=bridges;this.goals=goals;
            this.material=material;this.radius=radius;this.x=x;this.y=y;this.z=z;this.step=step;this.level=level;
        }
        String toolName(){return TOOL_NAMES[Arrays.asList(TOOLS).indexOf(tool)];}
        String selectionName(){return KIND_NAMES[Arrays.asList(KINDS).indexOf(kind)];}
        static MapHud parse(String raw){
            if(raw==null||raw.length()>1024)return null;
            String[] p=raw.split("\\t",-1);
            if(p.length!=16||!"MAP HUD1".equals(p[0])||!Arrays.asList(TOOLS).contains(p[1])||!Arrays.asList(KINDS).contains(p[4]))return null;
            try{
                int grid=Integer.parseInt(p[2]),stage=Integer.parseInt(p[3]),id=Integer.parseInt(p[5]);
                double x=Double.parseDouble(p[6]),y=Double.parseDouble(p[7]),z=Double.parseDouble(p[8]);
                int objects=Integer.parseInt(p[9]),bridges=Integer.parseInt(p[10]),goals=Integer.parseInt(p[11]),material=Integer.parseInt(p[12]),radius=Integer.parseInt(p[13]);
                double step=Double.parseDouble(p[14]),level=Double.parseDouble(p[15]);
                if(grid<0||grid>1||stage<0||stage>3||id<0||id>1000000||("none".equals(p[4])!=(id==0))||
                    id!=0&&stage!=0||"goal".equals(p[4])&&id>goals||id!=0&&!"goal".equals(p[4])&&id<1000||
                    stage==1&&!"bridge".equals(p[1])||!Double.isFinite(x)||!Double.isFinite(y)||!Double.isFinite(z)||
                    objects<0||objects>128||bridges<0||bridges>8||goals<0||goals>64||material<0||material>4||
                    !HeightBrush.valid(0,radius,step,level))return null;
                return new MapHud(p[1],p[4],grid!=0,stage,id,objects,bridges,goals,material,radius,x,y,z,step,level);
            }catch(NumberFormatException e){return null;}
        }
    }
    static final class HeightBrush {
        final int mode,radius;final double step,level;
        HeightBrush(int mode,int radius,double step,double level){this.mode=mode;this.radius=radius;this.step=step;this.level=level;}
        static boolean valid(int mode,int radius,double step,double level){
            return mode>=0&&mode<=2&&radius>=0&&radius<=3&&Double.isFinite(step)&&step>=0.1&&step<=2&&Double.isFinite(level)&&level>=-20&&level<=20;
        }
        static HeightBrush parse(String raw){
            if(raw==null||raw.length()>128)return null;
            String[] p=raw.split("\\t",-1);if(p.length!=4)return null;
            try{
                int mode=Integer.parseInt(p[0]),radius=Integer.parseInt(p[1]);double step=Double.parseDouble(p[2]),level=Double.parseDouble(p[3]);
                return valid(mode,radius,step,level)?new HeightBrush(mode,radius,step,level):null;
            }catch(NumberFormatException e){return null;}
        }
        static String payload(int mode,int radius,double step,double level){
            if(!valid(mode,radius,step,level))throw new IllegalArgumentException("Invalid height brush");
            return "["+mode+","+radius+","+step+","+level+"]";
        }
    }
    static final class Placement {
        final int orientation,layer,x,y,z;
        final boolean grid,mirror,precise,part,pending;
        Placement(int[] a){
            orientation=a[0];layer=a[1];grid=a[2]!=0;mirror=a[3]!=0;precise=a[4]!=0;
            part=a[5]!=0;pending=a[6]!=0;x=a[7];y=a[8];z=a[9];
        }
        static Placement parse(String raw){
            if(raw==null||raw.length()>128)return null;
            String[] fields=raw.split("\\t",-1);if(fields.length!=10)return null;
            int[] a=new int[10];
            try{for(int i=0;i<a.length;i++)a[i]=Integer.parseInt(fields[i]);}
            catch(NumberFormatException ex){return null;}
            if(!valid(a[0],a[1],a[7],a[8],a[9]))return null;
            for(int i=2;i<=6;i++)if(a[i]!=0&&a[i]!=1)return null;
            if(a[6]!=0&&a[5]==0)return null;
            return new Placement(a);
        }
        static boolean valid(int orientation,int layer,int x,int y,int z){
            return orientation>=0&&orientation<=23&&layer>=0&&layer<=16&&x>=-16&&x<=16&&y>=0&&y<=16&&z>=-16&&z<=16;
        }
        static String payload(int orientation,int layer,boolean grid,boolean mirror,boolean precise,boolean stage,int x,int y,int z){
            if(!valid(orientation,layer,x,y,z))throw new IllegalArgumentException("Invalid placement settings");
            return "["+orientation+","+layer+","+(grid?1:0)+","+(mirror?1:0)+","+(precise?1:0)+","+(stage?1:0)+","+x+","+y+","+z+"]";
        }
    }
    static boolean enabled(int state,Action action){
        if(!toolbar(state).contains(action))return false;
        switch(action){
            case ERASE:return has(state,SELECTION);
            case UNDO:return has(state,UNDO);
            case REDO:return has(state,REDO);
            case CONFIRM:return has(state,VALID);
            default:return true;
        }
    }
}
