package com.dpsmpx.craftyvehicles.ui;
import java.util.Properties;
public final class AboutContentTest {
    private static void check(boolean ok){if(!ok)throw new AssertionError();}
    public static void main(String[] args){
        check(AboutContent.REPOSITORY.equals("https://github.com/dpsmpx/Crafty_Wehicles"));
        check(AboutContent.title(true).equals("О программе"));
        check(AboutContent.description(true,false).contains("server"));
        check(AboutContent.description(false,true).contains("песочница"));
        Properties p=new Properties();p.setProperty("openssl","3.5.9");p.setProperty("ndk","27.2.12479018");
        check(AboutContent.version(p,"openssl",false).equals("3.5.9"));
        check(AboutContent.version(p,"ndk",true).equals("27.2.12479018"));
        p.setProperty("openssl","bad value");check(AboutContent.version(p,"openssl",true).equals("неизвестно"));
        StringBuilder text=new StringBuilder();for(int i=0;i<AboutContent.PAGE_CHARS-1;i++)text.append('x');
        text.appendCodePoint(0x1f680);text.append(" remainder");
        String source=text.toString();StringBuilder joined=new StringBuilder();
        for(int i=0;i<AboutContent.pageCount(source);i++)joined.append(AboutContent.page(source,i));
        check(joined.toString().equals(source));check(AboutContent.page("",0).isEmpty());
        System.out.println("About content and notice pagination OK");
    }
}
