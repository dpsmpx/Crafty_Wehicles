package com.dpsmpx.craftyvehicles.server;
import java.util.Locale;
public final class ServerLanguageTest {
    private static void check(boolean value){if(!value)throw new AssertionError();}
    public static void main(String[] args){
        check(ServerLanguage.text("Start server",Locale.US).equals("Start server"));
        check(ServerLanguage.text("Start server",new Locale("ru")).equals("Запустить сервер"));
        check(ServerLanguage.text("127.0.0.1:27851",new Locale("ru")).equals("127.0.0.1:27851"));
        Locale prior=Locale.getDefault();
        try{
            Locale.setDefault(new Locale("ru"));
            String[] modes={"Sandbox","Cargo co-op","Duel","Teams 2x2","Service duel","Sprint race","Capture 2x2","Slalom race","Highland duel","Highland teams 2x2","Highland capture 2x2"};
            String[] shown=ServerLanguage.labels(modes);
            check(shown.length==11&&shown[0].equals("Песочница")&&shown[7].equals("Слалом")&&shown[8].equals("Горная дуэль")&&shown[9].equals("Горный бой 2×2")&&shown[10].equals("Горный захват зон 2×2")&&modes[0].equals("Sandbox"));
            check(ServerLanguage.status("Stopped\n127.0.0.1:27851\nCommand refused").equals("Остановлен\n127.0.0.1:27851\nКоманда отклонена"));
            check(ServerLanguage.status("Foreground start failed: SecurityException").equals("Не удалось запустить фоновый сервис: SecurityException"));
            ServerLanguage.choose("en");
            check(ServerLanguage.text("Start server").equals("Start server"));
            check(ServerLanguage.status("Stopped\nCommand refused").equals("Stopped\nCommand refused"));
            Locale.setDefault(Locale.US);
            ServerLanguage.choose("ru");
            check(ServerLanguage.text("Language").equals("Язык"));
            check(ServerLanguage.labels(modes)[7].equals("Слалом"));
            check(ServerLanguage.status("Saved history exported\nHistory operation failed: Cannot open destination").equals("Сохранённая история экспортирована\nОшибка операции с историей: Не удалось открыть файл назначения"));
            check(ServerLanguage.status("History operation failed: custom error 42").endsWith("custom error 42"));
            check(ServerLanguage.status("Local IPv4: 127.0.0.1").equals("Local IPv4: 127.0.0.1"));
            ServerLanguage.choose("invalid");
            check(ServerLanguage.choice().equals("system")&&ServerLanguage.text("Start server").equals("Start server"));
        }finally{ServerLanguage.choose("system");Locale.setDefault(prior);}
    }
}
