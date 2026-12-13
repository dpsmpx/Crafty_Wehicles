package com.dpsmpx.craftyvehicles.nativepreview;

import android.graphics.Color;
import android.util.AtomicFile;
import java.io.FileOutputStream;

// Worker-only image composition and atomic storage; no Activity reference.
final class ModelComparisonImage {
    private ModelComparisonImage() {}
    static boolean save(AtomicFile file,int[] pixels,int side,String id,int orientation,int health,int state,boolean texture,String build){
            boolean saved=false;
            FileOutputStream stream=null;
            android.graphics.Bitmap sheet=null;
            try{
                // Stacked square views preserve every pixel, including at
                // the maximum 512x512. Plain labels identify both modes.
                final int header=76,label=30;
                sheet=android.graphics.Bitmap.createBitmap(side,2*side+header+2*label,android.graphics.Bitmap.Config.ARGB_8888);
                sheet.eraseColor(0xff202a36);
                sheet.setPixels(pixels,0,side,0,header+label,side,side);
                sheet.setPixels(pixels,side*side,side,0,header+2*label+side,side,side);
                android.graphics.Canvas canvas=new android.graphics.Canvas(sheet);
                android.graphics.Paint paint=new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
                paint.setColor(Color.WHITE);paint.setTextSize(13);
                canvas.drawText(id,8,17,paint);
                canvas.drawText("Orientation="+(orientation+1)+" health="+health+"% state="+state,8,34,paint);
                canvas.drawText("Texture="+texture+" | "+side+"x"+side+" | fixed camera",8,51,paint);
                paint.setTextSize(10);
                String stamp=ModelReview.clean(build,256);
                int fits=paint.breakText(stamp,true,Math.max(1,side-16),null);
                canvas.drawText(stamp.substring(0,fits),8,67,paint);
                paint.setTextSize(18);
                canvas.drawText("Legacy",8,header+22,paint);
                canvas.drawText("Detailed",8,header+label+side+22,paint);
                stream=file.startWrite();
                if(!sheet.compress(android.graphics.Bitmap.CompressFormat.PNG,100,stream))throw new java.io.IOException();
                file.finishWrite(stream);stream=null;saved=true;
            }catch(java.io.IOException|RuntimeException ex){if(stream!=null)file.failWrite(stream);}
            finally{if(sheet!=null)sheet.recycle();}
        return saved;
    }
}
