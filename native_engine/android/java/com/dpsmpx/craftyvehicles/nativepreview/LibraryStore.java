package com.dpsmpx.craftyvehicles.nativepreview;

import android.util.AtomicFile;
import java.io.*;

final class LibraryStore {
    private final boolean maps;
    private final AtomicFile file;
    LibraryStore(File directory,boolean maps){
        this(directory,maps,false);
    }
    LibraryStore(File directory,boolean maps,boolean recovery){
        this.maps=maps;file=new AtomicFile(new File(directory,recovery?(maps?"native-private-map-draft.cvlib":"native-private-draft.cvlib"):maps?"native-map-library.cvlib":"native-vehicle-library.cvlib"));
    }
    private LibraryStore(File directory,String filename){
        maps=false;file=new AtomicFile(new File(directory,filename));
    }
    static LibraryStore trialHistory(File directory){return new LibraryStore(directory,"native-draft-trials.cvlib");}
    NamedLibrary read()throws IOException{
        File base=file.getBaseFile();
        if(!base.exists()&&!new File(base.getPath()+".bak").exists()&&!new File(base.getPath()+".new").exists())return new NamedLibrary(maps);
        try(FileInputStream in=file.openRead()){
            return NamedLibrary.decodeStream(new BufferedInputStream(in,8192),in.getChannel().size(),maps);
        }
    }
    void write(NamedLibrary library)throws IOException{
        // Reject accidental map/vehicle cross-writes before opening AtomicFile.
        if(library==null||!library.matchesKind(maps))throw new IOException("Library kind");
        library.encodedLength();FileOutputStream stream=null;
        try{
            stream=file.startWrite();
            library.writeEncoded(new BufferedOutputStream(stream,8192));
            file.finishWrite(stream);
        }
        catch(IOException|RuntimeException ex){if(stream!=null)file.failWrite(stream);throw ex;}
        // AtomicFile.finishWrite may log rather than throw on some OS releases.
        // Verify persisted bytes before reporting the operation as successful.
        try(FileInputStream in=file.openRead()){
            if(!library.matchesEncoding(new BufferedInputStream(in,8192)))throw new IOException("Library write verification");
        }
    }
    static AtomicFile legacy(File directory,boolean maps,int slot){
        if(slot<0||slot>3)throw new IllegalArgumentException("Invalid legacy slot");
        String name=maps?"native-map-"+(slot+1)+".json":slot==0?"native-blueprint.json":"native-blueprint-"+slot+".json";
        return new AtomicFile(new File(directory,name));
    }
}
