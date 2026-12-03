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
        if(has(state,MAP))return Arrays.asList(Action.MAP_TOOLS,Action.MAP_STUDIO,Action.ERASE,Action.UNDO,Action.REDO);
        if(has(state,PREVIEW))return Arrays.asList(Action.CONFIRM,Action.CANCEL,Action.TOOLS,Action.UNDO,Action.REDO);
        return Arrays.asList(Action.PARTS,Action.TOOLS,Action.SELECTION,Action.WORKSPACE,Action.UNDO,Action.REDO);
    }
    static boolean has(int state,int flag){return (state&flag)!=0;}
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
