package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.Locale;
public final class UiLanguageTest {
    private static void check(boolean value){if(!value)throw new AssertionError();}
    public static void main(String[] args){
        check(UiLanguage.russian("system",new Locale("ru","RU")));
        check(!UiLanguage.russian("en",new Locale("ru","RU")));
        check(UiLanguage.russian("ru",Locale.US));
        check(!UiLanguage.russian("system",Locale.US));
        check(UiLanguage.normalize("unknown").equals("system"));
        check(UiLanguage.normalize(null).equals("system"));
        String[] original={"EDIT","Host LAN","map_contract",""};
        String[] translated=UiLanguage.labels(original,true);
        check(translated[0].equals("РЕД.")&&translated[1].equals("Создать LAN"));
        check(translated[2].equals("map_contract")&&translated[3].isEmpty());
        check(original[0].equals("EDIT")&&original!=translated);
        check(UiLanguage.text("Game sound",false).equals("Game sound"));
        check(UiLanguage.text(null,true)==null);
    }
}
