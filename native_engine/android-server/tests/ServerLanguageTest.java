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
            String[] modes={"Sandbox","Cargo co-op","Duel","Teams 2x2","Service duel","Sprint race","Capture 2x2","Slalom race"};
            String[] shown=ServerLanguage.labels(modes);
            check(shown.length==8&&shown[0].equals("Песочница")&&shown[7].equals("Слалом")&&modes[0].equals("Sandbox"));
            check(ServerLanguage.status("Stopped\n127.0.0.1:27851\nCommand refused").equals("Остановлен\n127.0.0.1:27851\nКоманда отклонена"));
            check(ServerLanguage.status("Foreground start failed: SecurityException").equals("Не удалось запустить фоновый сервис: SecurityException"));
        }finally{Locale.setDefault(prior);}
    }
}
