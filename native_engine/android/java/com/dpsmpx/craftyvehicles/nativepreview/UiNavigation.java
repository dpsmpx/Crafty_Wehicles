package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.ArrayDeque;

// One overlay navigation stack. A root opened from the HUD returns to the HUD,
// while a child opened from Home returns to its parent, not a second dialog.
final class UiNavigation {
    enum Page {HOME,PLAY,SANDBOX,RACE,COMBAT,ENGINEERING,CONVOY,MAP_STUDIO,MULTIPLAYER,HOST,CAREER,CAREER_BRANCH,SETTINGS,DIAGNOSTICS}
    private final ArrayDeque<Page> stack=new ArrayDeque<>();
    UiNavigation(){reset(Page.HOME);}
    void reset(Page page){stack.clear();stack.push(page);}
    Page current(){return stack.peek();}
    void push(Page page){if(page!=current())stack.push(page);}
    boolean back(){if(stack.size()<=1)return false;stack.pop();return true;}
    int depth(){return stack.size();}
}
