package com.dpsmpx.craftyvehicles.ui;

import java.util.Properties;

// Shared offline content for the game and dedicated server.
public final class AboutContent {
    private AboutContent(){}
    public static final String REPOSITORY="https://github.com/dpsmpx/Crafty_Wehicles";
    public static final String AUTHOR="dpsmpx";
    public static final String OPENSSL="licenses/OpenSSL.txt";
    public static final String TOOLCHAIN="licenses/NDK-toolchain.txt";
    public static final String NDK="licenses/NDK.txt";
    public static final String METADATA="licenses/components.properties";
    public static final int PAGE_CHARS=12000;
    public static String title(boolean ru){return ru?"О программе":"About";}
    public static String description(boolean server,boolean ru){
        if(server)return ru?
            "Выделенный сервер Crafty Vehicles для совместной игры по локальной сети: комнаты, гонки, бои, доставка грузов и совместное строительство.":
            "Crafty Vehicles dedicated LAN server: rooms, racing, combat, cargo delivery and shared construction.";
        return ru?
            "Трёхмерная инженерная песочница. Собирайте модульные машины, настраивайте подвеску, двигатели и механизмы, испытывайте конструкции, проходите гонки и задания, создавайте карты и играйте по локальной сети.":
            "A 3D engineering sandbox. Build modular vehicles, tune suspension, motors and mechanisms, test designs, race, complete missions, create maps and play over LAN.";
    }
    public static String version(Properties values,String key,boolean ru){
        String value=values.getProperty(key,"").trim();
        return value.matches("[0-9][0-9A-Za-z.\\-]{0,39}")?value:(ru?"неизвестно":"unknown");
    }
    public static int pageCount(String text){return Math.max(1,(text.length()+PAGE_CHARS-1)/PAGE_CHARS);}
    public static String page(String text,int number){
        if(number<0||number>=pageCount(text))throw new IllegalArgumentException("page");
        int start=number*PAGE_CHARS,end=Math.min(text.length(),start+PAGE_CHARS);
        // Keep surrogate pairs together, without losing or duplicating text.
        if(start>0&&start<text.length()&&Character.isLowSurrogate(text.charAt(start)))start--;
        if(end>0&&end<text.length()&&Character.isLowSurrogate(text.charAt(end)))end--;
        return text.substring(start,end);
    }
}
