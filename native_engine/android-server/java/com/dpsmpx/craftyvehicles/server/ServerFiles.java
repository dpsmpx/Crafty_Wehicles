package com.dpsmpx.craftyvehicles.server;

import android.content.Context;
import android.content.SharedPreferences;
import android.util.AtomicFile;
import java.io.*;
import java.util.concurrent.atomic.AtomicBoolean;

final class ServerFiles {
    // Limit equals the server welcome budget; native validation is stricter
    // when required by the map schema and canonical wire encoding.
    static final int MAX_MAP=256*1024-16;
    private static final AtomicBoolean IMPORTING=new AtomicBoolean();
    private static final AtomicBoolean JOURNAL_BUSY=new AtomicBoolean();
    static boolean beginJournalOperation(){return JOURNAL_BUSY.compareAndSet(false,true);}
    static boolean journalBusy(){return JOURNAL_BUSY.get();}
    static void finishJournalOperation(){JOURNAL_BUSY.set(false);}
    private static File journalPart(Context c,int index){
        return new File(c.getFilesDir(),index==0?"matches.jsonl":"matches.jsonl."+index);
    }
    static void exportJournal(Context c,OutputStream output)throws IOException{
        byte[] chunk=new byte[8192];
        for(int i=0;i<4;i++){
            File part=journalPart(c,i);
            if(!part.exists())continue;
            if(!part.isFile())throw new IOException("Invalid history segment");
            // Stream even an oversized legacy file; never load it into memory.
            try(InputStream input=new FileInputStream(part)){
                long remaining=part.length();
                while(remaining>0){
                    int n=input.read(chunk,0,(int)Math.min(chunk.length,remaining));
                    if(n<=0)throw new IOException("History segment changed or unreadable");
                    output.write(chunk,0,n);remaining-=n;
                }
            }
        }
        output.flush();
    }
    static void clearJournal(Context c)throws IOException{
        // Clear newest first, leaving a contiguous prefix if interrupted.
        for(int i=3;i>=0;i--){
            File part=journalPart(c,i);
            if(part.exists()&&(!part.isFile()||!part.delete()))throw new IOException("Could not remove history segment "+i);
        }
    }
    static boolean beginImport(){return IMPORTING.compareAndSet(false,true);}
    static boolean importing(){return IMPORTING.get();}
    static void finishImport(){IMPORTING.set(false);}
    static byte[] readMap(InputStream input)throws IOException{
        ByteArrayOutputStream out=new ByteArrayOutputStream();
        byte[] chunk=new byte[4096];
        int n;
        while((n=input.read(chunk))!=-1){
            if(n==0){int one=input.read();if(one==-1)break;if(out.size()==MAX_MAP)throw new IOException("Map too large");out.write(one);continue;}
            if(n>MAX_MAP-out.size())throw new IOException("Map too large");
            out.write(chunk,0,n);
        }
        if(out.size()==0)throw new IOException("Empty map");
        return out.toByteArray();
    }
    static AtomicFile map(Context c){return new AtomicFile(new File(c.getFilesDir(),"selected-map.json"));}
    static synchronized byte[] loadMap(Context c)throws IOException{try(InputStream input=map(c).openRead()){return readMap(input);}}
    static synchronized void saveMap(Context c,byte[] data)throws IOException{
        AtomicFile file=map(c);FileOutputStream stream=file.startWrite();
        try{stream.write(data);file.finishWrite(stream);}catch(IOException|RuntimeException e){file.failWrite(stream);throw e;}
    }
    static boolean hasMap(Context c){return map(c).getBaseFile().isFile();}
    static synchronized void clearMap(Context c){map(c).delete();}
    static SharedPreferences prefs(Context c){return c.getSharedPreferences("server_room",Context.MODE_PRIVATE);}
    static RoomConfig load(Context c){
        try{
            SharedPreferences p=prefs(c);
            return new RoomConfig(p.getInt("port",27851),p.getInt("capacity",8),p.getInt("grace",30),p.getInt("mode",0),
                p.getBoolean("lan",false),p.getBoolean("discover",false),p.getBoolean("custom",false));
        }catch(IllegalArgumentException|ClassCastException e){return new RoomConfig(27851,8,30,0,false,false,false);}
    }
    static void save(Context c,RoomConfig config){
        prefs(c).edit().putInt("port",config.port).putInt("capacity",config.capacity).putInt("grace",config.grace).putInt("mode",config.mode)
            .putBoolean("lan",config.lan).putBoolean("discover",config.discover).putBoolean("custom",config.custom).apply();
    }
}
