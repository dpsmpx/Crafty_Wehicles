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
        check(UiLanguage.text("Garage",true).equals("Гараж"));
        check(UiLanguage.text("Free for all",true).equals("Каждый за себя"));
        check(UiLanguage.text("3 minutes",true).equals("3 минуты"));
        check(UiLanguage.hud("Free for all | running | 60 s\nSurvivors 4/4 | Rivals 3",true).equals("Каждый за себя | выполняется | 60 s\nУцелели 4/4 | Соперники 3"));
        check(UiLanguage.text("Import file",true).equals("Импорт файла"));
        check(UiLanguage.text("Quick save",true).equals("Быстрое сохранение"));
        check(UiLanguage.text("Keep open",true).equals("Закрепить"));
        check(UiLanguage.text("Show construction grid",true).equals("Показывать сетку"));
        check(UiLanguage.text("Preview coordinates",true).equals("Предпросмотр по координатам"));
        check(UiLanguage.text("Transform selection",true).equals("Трансформация выделения"));
        check(UiLanguage.text("Reset orientation",true).equals("Сбросить ориентацию"));
        check(UiLanguage.text("Connection profile",true).equals("Параметры соединения"));
        check(UiLanguage.text("tuning_wheel_config",true).equals("Настройка колеса"));
        check(UiLanguage.text("tuning_wheel_config",false).equals("Wheel tuning"));
        check(UiLanguage.text("Logic connections",true).equals("Логические связи"));
        check(UiLanguage.text("Signal sources",true).equals("Источники сигнала"));
        check(UiLanguage.text("manual",true).equals("Ручной"));
        check(UiLanguage.text("New connection",true).equals("Новое соединение"));
        check(UiLanguage.text("Sort parts",true).equals("Сортировка деталей"));
        check(UiLanguage.text("Recover draft",true).equals("Восстановить чертёж"));
        check(UiLanguage.text("Recover map draft",true).equals("Восстановить чертёж карты"));
        check(UiLanguage.text("Quick save map",true).equals("Быстрое сохранение карты"));
        check(UiLanguage.text("Unsaved changes",true).equals("Несохранённые изменения"));
        check(UiLanguage.text("Recovery current",true).equals("Резервная копия актуальна"));
        check(UiLanguage.text("Save copy first",true).equals("Сначала сохранить копию"));
        check(UiLanguage.text("Replace current map",true).equals("Заменить текущую карту"));
        check(UiLanguage.text("Merge library backup",true).equals("Объединить с резервной копией"));
        check(UiLanguage.text("Library backup exported",false).equals("Library backup exported"));
        check(UiLanguage.text("Sort designs",true).equals("Сортировка сохранений"));
        check(UiLanguage.text("Touch controls",true).equals("Сенсорное управление"));
        check(UiLanguage.text("Control opacity",false).equals("Control opacity"));
        check(UiLanguage.text("Off-road steering wheel",true).equals("Управляемое внедорожное колесо"));
        check(UiLanguage.hud("Mission 2/3 | 15.0 s | running\nGoal: cargo 42 | release in zone",true).equals("Миссия 2/3 | 15.0 s | выполняется\nЦель: cargo 42 | освободить в зоне"));
        check(UiLanguage.hud("LAN host | player 17 | 127.0.0.1:27851",true).equals("LAN хост | Игрок 17 | 127.0.0.1:27851"));
        check(UiLanguage.hud("unknown | unknown\n",true).equals("unknown | unknown\n"));
        check(UiLanguage.hud("LESSON COMPLETE — Game actions > View lesson result",true).equals("УРОК ЗАВЕРШЁН — Игровые действия → результат урока"));
        check(UiLanguage.hud("LESSON 1/3: Reverse toward the crate; Equipment > winch attach.",true).startsWith("УРОК 1/3:"));
        check(UiLanguage.text("Open Game actions > View lesson result",true).equals("Откройте игровые действия → результат урока"));
        check(UiLanguage.hud("Mission 2/3 | running",false).equals("Mission 2/3 | running"));
    }
}
