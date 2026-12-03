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
        System.out.println("Editor UI capability tests passed");
    }
}
