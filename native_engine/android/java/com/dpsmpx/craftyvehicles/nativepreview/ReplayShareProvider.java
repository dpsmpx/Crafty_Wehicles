package com.dpsmpx.craftyvehicles.nativepreview;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;
import java.io.File;
import java.io.FileNotFoundException;

// Non-exported provider, accessible only through Android per-URI read grants.
// Never resolves arbitrary paths or exposes the replay library.
public final class ReplayShareProvider extends ContentProvider {
    static final String AUTHORITY="com.dpsmpx.craftyvehicles.nativepreview.replayshare";
    static File directory(android.content.Context context){return new File(context.getCacheDir(),"replay-share");}
    static Uri uri(String token){return new Uri.Builder().scheme("content").authority(AUTHORITY).appendPath(token).build();}
    @Override public boolean onCreate(){return true;}
    private File resolve(Uri uri){
        if(uri==null||!"content".equals(uri.getScheme())||!AUTHORITY.equals(uri.getAuthority())||
            uri.getPathSegments().size()!=1||uri.getQuery()!=null||uri.getFragment()!=null||getContext()==null)return null;
        return ReplayStore.sharedFile(directory(getContext()),uri.getPathSegments().get(0),System.currentTimeMillis());
    }
    @Override public String getType(Uri uri){return resolve(uri)==null?null:"application/octet-stream";}
    @Override public Cursor query(Uri uri,String[] projection,String selection,String[] args,String sort){
        File file=resolve(uri);
        String[] columns=projection==null?new String[]{OpenableColumns.DISPLAY_NAME,OpenableColumns.SIZE}:projection;
        MatrixCursor cursor=new MatrixCursor(columns,1);
        if(file==null)return cursor;
        Object[] values=new Object[columns.length];
        for(int i=0;i<columns.length;i++){
            if(OpenableColumns.DISPLAY_NAME.equals(columns[i]))values[i]="crafty-vehicles-replay.crp";
            else if(OpenableColumns.SIZE.equals(columns[i]))values[i]=file.length();
        }
        cursor.addRow(values);return cursor;
    }
    @Override public ParcelFileDescriptor openFile(Uri uri,String mode)throws FileNotFoundException{
        File file=resolve(uri);
        if(!"r".equals(mode)||file==null)throw new FileNotFoundException("Replay share unavailable");
        return ParcelFileDescriptor.open(file,ParcelFileDescriptor.MODE_READ_ONLY);
    }
    @Override public Uri insert(Uri uri,ContentValues values){throw new UnsupportedOperationException("Read only");}
    @Override public int delete(Uri uri,String selection,String[] args){throw new UnsupportedOperationException("Read only");}
    @Override public int update(Uri uri,ContentValues values,String selection,String[] args){throw new UnsupportedOperationException("Read only");}
}
