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
