package com.dpsmpx.craftyvehicles.ui;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.ActivityNotFoundException;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.widget.*;
import android.graphics.Typeface;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.Properties;

// No network access or permission required to read bundled notices.
public final class AboutDialog {
    private AboutDialog(){}
    private static String label(boolean ru,String en,String rus){return ru?rus:en;}
    private static int dp(Activity host,int size){return Math.round(size*host.getResources().getDisplayMetrics().density);}
    private static LinearLayout content(Activity host){
        LinearLayout body=new LinearLayout(host);body.setOrientation(LinearLayout.VERTICAL);
        body.setPadding(dp(host,20),dp(host,12),dp(host,20),dp(host,12));return body;
    }
    private static ScrollView scroll(Activity host,LinearLayout body){
        ScrollView view=new ScrollView(host);view.addView(body);return view;
    }
    private static TextView text(Activity host,LinearLayout body,String value,boolean bold){
        TextView row=new TextView(host);row.setText(value);row.setTextSize(bold?18:15);
        if(bold)row.setTypeface(null,Typeface.BOLD);
        row.setTextIsSelectable(!bold);row.setPadding(0,dp(host,6),0,dp(host,6));body.addView(row);return row;
    }
    private static void button(Activity host,LinearLayout body,String title,Runnable run){
        Button b=new Button(host);b.setText(title);b.setMinHeight(dp(host,48));b.setOnClickListener(v->run.run());body.addView(b);
    }
    @SuppressWarnings("deprecation")
    private static String version(Activity host,boolean ru){
        try{
            PackageInfo p=host.getPackageManager().getPackageInfo(host.getPackageName(),0);
            return p.versionName+" ("+p.versionCode+")";
        }catch(PackageManager.NameNotFoundException ex){return label(ru,"unknown","неизвестно");}
    }
    private static Properties metadata(Activity host){
        Properties result=new Properties();
        try(InputStream in=host.getAssets().open(AboutContent.METADATA)){result.load(in);}
        catch(IOException|IllegalArgumentException ex){result.clear();}
        return result;
    }
    private static String readNotice(Activity host,String asset)throws IOException{
        try(InputStream in=host.getAssets().open(asset);ByteArrayOutputStream out=new ByteArrayOutputStream()){
            byte[] buf=new byte[8192];int n;
            while((n=in.read(buf))!=-1){
                if(out.size()+n>8*1024*1024)throw new IOException("notice size");
                out.write(buf,0,n);
            }
            if(out.size()==0)throw new IOException("empty notice");
            return new String(out.toByteArray(),StandardCharsets.UTF_8);
        }
    }
    private static void notice(Activity host,boolean ru,String name,String asset){
        final String value;
        try{value=readNotice(host,asset);}
        catch(IOException ex){
            new AlertDialog.Builder(host).setTitle(name).setMessage(label(ru,"Bundled notice unavailable. Check the installed build.","Текст лицензии недоступен. Проверьте установленную сборку."))
                .setPositiveButton(label(ru,"Close","Закрыть"),null).show();return;
        }
        LinearLayout body=content(host);TextView row=text(host,body,"",false);
        row.setTypeface(Typeface.MONOSPACE);row.setTextSize(13);
        ScrollView scroll=scroll(host,body);int[] page={0};
        AlertDialog dialog=new AlertDialog.Builder(host).setView(scroll)
            .setNegativeButton(label(ru,"Previous","Назад"),null)
            .setNeutralButton(label(ru,"Next","Далее"),null)
            .setPositiveButton(label(ru,"Close","Закрыть"),null).create();
        Runnable refresh=()->{
            dialog.setTitle(name+" — "+(page[0]+1)+"/"+AboutContent.pageCount(value));
            row.setText(AboutContent.page(value,page[0]));scroll.scrollTo(0,0);
            dialog.getButton(AlertDialog.BUTTON_NEGATIVE).setEnabled(page[0]>0);
            dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setEnabled(page[0]+1<AboutContent.pageCount(value));
        };
        dialog.setOnShowListener(d->{
            dialog.getButton(AlertDialog.BUTTON_NEGATIVE).setOnClickListener(v->{if(page[0]>0){page[0]--;refresh.run();}});
            dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(v->{if(page[0]+1<AboutContent.pageCount(value)){page[0]++;refresh.run();}});
            refresh.run();
        });dialog.show();
    }
    public static void show(Activity host,boolean ru,boolean server){
        LinearLayout body=content(host);
        text(host,body,server?"Crafty Vehicles Server":"Crafty Vehicles",true);
        text(host,body,label(ru,"Version: ","Версия: ")+version(host,ru),false);
        text(host,body,label(ru,"Developer: ","Разработчик: ")+AboutContent.AUTHOR,false);
        text(host,body,AboutContent.description(server,ru),false);
        text(host,body,AboutContent.REPOSITORY,false);
        button(host,body,label(ru,"Open repository","Открыть репозиторий"),()->{
            try{host.startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse(AboutContent.REPOSITORY)));}
            catch(ActivityNotFoundException|SecurityException ex){
                Toast.makeText(host,label(ru,"No browser available. Copy the address above.","Браузер недоступен. Скопируйте адрес выше."),Toast.LENGTH_LONG).show();
            }
        });
        text(host,body,label(ru,"Third-party components and licenses","Сторонние компоненты и лицензии"),true);
        Properties meta=metadata(host);
        text(host,body,"OpenSSL SSL / Crypto "+AboutContent.version(meta,"openssl",ru)+" — Apache-2.0",false);
        button(host,body,label(ru,"OpenSSL license","Лицензия OpenSSL"),()->notice(host,ru,"OpenSSL",AboutContent.OPENSSL));
        text(host,body,"LLVM / Android NDK "+AboutContent.version(meta,"ndk",ru),false);
        text(host,body,label(ru,
            "Native C++ runtime and compiler support: libc++, libc++abi, compiler-rt. Apache-2.0 WITH LLVM-exception; legacy dual MIT / University of Illinois (NCSA-style) terms and other third-party notices are included in the original NDK files.",
            "Нативная среда C++ и поддержка компилятора: libc++, libc++abi, compiler-rt. Apache-2.0 WITH LLVM-exception; прежние двойные условия MIT / University of Illinois (NCSA-style) и другие сторонние уведомления включены в оригинальные файлы NDK."),false);
        button(host,body,label(ru,"Full NDK toolchain notices","Полные лицензии инструментальной цепочки NDK"),()->notice(host,ru,"NDK toolchain",AboutContent.TOOLCHAIN));
        button(host,body,label(ru,"Full NDK notices","Полные уведомления NDK"),()->notice(host,ru,"Android NDK",AboutContent.NDK));
        text(host,body,label(ru,
            "Android system APIs, EGL/GLES and OS libraries are provided by the device. Godot reference code and desktop build tools are not bundled in this APK. The complete upstream NDK notices include components not necessarily linked into this app.",
            "Системные API Android, EGL/GLES и библиотеки ОС предоставляются устройством. Исторический Godot и инструменты настольной сборки не включены в этот APK. Полные уведомления NDK содержат также компоненты, которые могут не входить в приложение."),false);
        new AlertDialog.Builder(host).setTitle(AboutContent.title(ru)).setView(scroll(host,body))
            .setPositiveButton(label(ru,"Close","Закрыть"),null).show();
    }
}
