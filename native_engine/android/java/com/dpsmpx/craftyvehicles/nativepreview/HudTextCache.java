package com.dpsmpx.craftyvehicles.nativepreview;

// UI-owned single-entry cache: diagnostics/FPS-only updates do not need
// to concatenate or translate the unchanged game report. The language
// and both raw sections are part of the key.
final class HudTextCache {
    private String primary,game,localized;
    private boolean russian;
    String render(HudState state,boolean useRussian){
        if(localized==null||russian!=useRussian||!state.primary.equals(primary)||!state.game.equals(game)){
            primary=state.primary;game=state.game;russian=useRussian;
            localized=UiLanguage.hud(state.gameplay(),useRussian);
        }
        return localized;
    }
    void clear(){primary=game=localized=null;}
}
