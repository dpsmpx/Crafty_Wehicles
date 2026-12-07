package com.dpsmpx.craftyvehicles.ui;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.view.View;
import com.dpsmpx.craftyvehicles.net.LanInvitation;

// Display-only, no bitmap cache or file sharing. Integer pixel modules with
// a four-module quiet zone; no interpolation, regardless of app theme.
public final class InvitationQrView extends View {
    private final boolean[][] matrix;
    private final Paint paint=new Paint();
    public InvitationQrView(Context context,LanInvitation invite,String description){
        super(context);matrix=invite.qrMatrix();
        setContentDescription(description);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_YES);
    }
    @Override protected void onMeasure(int widthSpec,int heightSpec){
        int desired=Math.round(280*getResources().getDisplayMetrics().density);
        int w=resolveSize(desired,widthSpec),h=resolveSize(desired,heightSpec);
        setMeasuredDimension(w,h);
    }
    @Override protected void onDraw(Canvas canvas){
        super.onDraw(canvas);
        canvas.drawColor(0xffffffff);
        int scale=Math.min(getWidth(),getHeight())/(matrix.length+8);
        if(scale<1)return;
        int x=(getWidth()-matrix.length*scale)/2,y=(getHeight()-matrix.length*scale)/2;
        paint.setColor(0xff000000);paint.setAntiAlias(false);
        for(int row=0;row<matrix.length;row++)for(int col=0;col<matrix.length;col++)
            if(matrix[row][col])canvas.drawRect(x+col*scale,y+row*scale,x+(col+1)*scale,y+(row+1)*scale,paint);
    }
}
