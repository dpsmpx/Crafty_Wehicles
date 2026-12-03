package com.dpsmpx.craftyvehicles.nativepreview;
import static com.dpsmpx.craftyvehicles.nativepreview.EditorUiState.*;
public final class EditorUiStateTest {
    private static void check(boolean ok,String name){if(!ok)throw new AssertionError(name);}
    public static void main(String[] args){
        check(toolbar(0).isEmpty(),"no driving editor controls");
        check(toolbar(EDIT).size()==6&&toolbar(EDIT).contains(Action.PARTS),"six private actions");
        check(!enabled(EDIT,Action.UNDO)&&enabled(EDIT|UNDO,Action.UNDO),"history enable");
        check(toolbar(EDIT|MAP).size()==5&&!toolbar(EDIT|MAP).contains(Action.PARTS),"map only");
        check(!enabled(EDIT|MAP,Action.ERASE)&&enabled(EDIT|MAP|SELECTION,Action.ERASE),"map selection");
        check(toolbar(EDIT|PREVIEW).contains(Action.CANCEL)&&!enabled(EDIT|PREVIEW,Action.CONFIRM),"invalid preview");
        check(enabled(EDIT|PREVIEW|VALID,Action.CONFIRM)&&!toolbar(EDIT).contains(Action.CONFIRM),"valid preview only");
        check(!enabled(EDIT|MAP|PREVIEW|VALID,Action.CONFIRM),"map context wins");
        Placement p=Placement.parse("23\t16\t1\t0\t1\t1\t1\t-16\t16\t16");
        check(p!=null&&p.orientation==23&&p.layer==16&&p.grid&&!p.mirror&&p.precise&&p.part&&p.pending&&p.x==-16,"placement snapshot");
        check(Placement.parse("0\t0\t1\t0\t0\t0\t1\t0\t0\t0")==null,"pending requires part");
        check(Placement.parse("24\t0\t1\t0\t0\t1\t0\t0\t0\t0")==null,"orientation bound");
        check(Placement.parse("0\t0\t2\t0\t0\t1\t0\t0\t0\t0")==null,"boolean bound");
        check(Placement.parse("0\t0\t1\t0\t0\t1\t0\t0\t-1\t0")==null,"coordinate bound");
        check(Placement.parse("0\t0")==null,"truncated snapshot");
        check(Placement.payload(23,16,true,false,true,true,-16,16,16).equals("[23,16,1,0,1,1,-16,16,16]"),"combined payload");
        try{Placement.payload(0,0,true,false,false,true,17,0,0);throw new AssertionError("invalid payload");}catch(IllegalArgumentException expected){}
        System.out.println("Editor UI capability and placement tests passed");
    }
}
