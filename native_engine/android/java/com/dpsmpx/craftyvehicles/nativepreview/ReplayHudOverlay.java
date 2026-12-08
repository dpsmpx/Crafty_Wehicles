package com.dpsmpx.craftyvehicles.nativepreview;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.text.Layout;
import android.text.StaticLayout;
import android.text.TextPaint;
import android.text.TextUtils;
import android.opengl.GLES30;
import android.opengl.GLUtils;
import java.io.IOException;

// Owned by the export EGL thread. No readback, Activity, or live renderer handle.
final class ReplayHudOverlay implements AutoCloseable {
    private final int width,height,margin,bitmapWidth,bitmapHeight;
    private final int[] texture={0},vao={0};
    private final int[] saved=new int[4];
    private final TextPaint paint=new TextPaint(Paint.ANTI_ALIAS_FLAG);
    private final Paint background=new Paint(Paint.ANTI_ALIAS_FLAG);
    private Bitmap bitmap;
    private Canvas canvas;
    private int program,rectLocation,samplerLocation;
    private String previous="";
    private boolean uploaded;
    private static final String VERTEX="#version 300 es\n"+
        "uniform vec4 rect; out vec2 uv;\n"+
        "void main(){ vec2 p=vec2(float(gl_VertexID & 1),float(gl_VertexID >> 1)); uv=p; gl_Position=vec4(rect.x+p.x*rect.z,rect.y-p.y*rect.w,0.,1.); }";
    private static final String FRAGMENT="#version 300 es\n"+
        "precision mediump float; in vec2 uv; uniform sampler2D image; out vec4 color;\n"+
        "void main(){color=texture(image,uv);}";
    ReplayHudOverlay(int width,int height){
        this.width=width;this.height=height;
        margin=Math.max(8,height/45);bitmapWidth=width-2*margin;bitmapHeight=height/2;
        paint.setColor(Color.WHITE);paint.setTypeface(Typeface.create("sans-serif",Typeface.NORMAL));
        background.setColor(0xD0141820);
    }
    private static int shader(int type,String source)throws IOException{
        int handle=GLES30.glCreateShader(type);
        GLES30.glShaderSource(handle,source);GLES30.glCompileShader(handle);
        int[] status={0};GLES30.glGetShaderiv(handle,GLES30.GL_COMPILE_STATUS,status,0);
        if(status[0]==0){GLES30.glDeleteShader(handle);throw new IOException("Replay HUD shader");}
        return handle;
    }
    private void initialize()throws IOException{
        if(program!=0)return;
        int vertex=0,fragment=0;
        try{
            vertex=shader(GLES30.GL_VERTEX_SHADER,VERTEX);fragment=shader(GLES30.GL_FRAGMENT_SHADER,FRAGMENT);
            program=GLES30.glCreateProgram();GLES30.glAttachShader(program,vertex);GLES30.glAttachShader(program,fragment);GLES30.glLinkProgram(program);
            int[] status={0};GLES30.glGetProgramiv(program,GLES30.GL_LINK_STATUS,status,0);
            if(status[0]==0)throw new IOException("Replay HUD program");
            rectLocation=GLES30.glGetUniformLocation(program,"rect");samplerLocation=GLES30.glGetUniformLocation(program,"image");
            if(rectLocation<0||samplerLocation<0)throw new IOException("Replay HUD uniforms");
            GLES30.glGenTextures(1,texture,0);GLES30.glGenVertexArrays(1,vao,0);
            if(texture[0]==0||vao[0]==0)throw new IOException("Replay HUD resources");
            bitmap=Bitmap.createBitmap(bitmapWidth,bitmapHeight,Bitmap.Config.ARGB_8888);
            canvas=new Canvas(bitmap);
        }finally{if(vertex!=0)GLES30.glDeleteShader(vertex);if(fragment!=0)GLES30.glDeleteShader(fragment);}
    }
    private StaticLayout layout(String text,int maxLines){
        return StaticLayout.Builder.obtain(text,0,text.length(),paint,bitmapWidth-2*margin)
            .setAlignment(Layout.Alignment.ALIGN_NORMAL).setIncludePad(false).setMaxLines(maxLines)
            .setEllipsize(TextUtils.TruncateAt.END).build();
    }
    private void upload(String text)throws IOException{
        bitmap.eraseColor(Color.TRANSPARENT);
        float size=Math.max(12,height/25f),minimum=Math.max(10,height/36f);
        StaticLayout layout;
        do{
            paint.setTextSize(size);layout=layout(text,64);
            if(layout.getHeight()+2*margin<=bitmapHeight||size<=minimum)break;
            size=Math.max(minimum,size-1);
        }while(true);
        if(layout.getHeight()+2*margin>bitmapHeight){
            int lines=0;
            while(lines<layout.getLineCount()&&layout.getLineBottom(lines)+2*margin<=bitmapHeight)lines++;
            layout=layout(text,Math.max(1,lines));
        }
        float right=0;
        for(int i=0;i<layout.getLineCount();i++)right=Math.max(right,layout.getLineRight(i));
        canvas.drawRoundRect(0,0,Math.min(bitmapWidth,right+2*margin),Math.min(bitmapHeight,layout.getHeight()+2*margin),margin*0.65f,margin*0.65f,background);
        canvas.save();canvas.translate(margin,margin);layout.draw(canvas);canvas.restore();
        GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D,GLES30.GL_TEXTURE_MIN_FILTER,GLES30.GL_LINEAR);
        GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D,GLES30.GL_TEXTURE_MAG_FILTER,GLES30.GL_LINEAR);
        GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D,GLES30.GL_TEXTURE_WRAP_S,GLES30.GL_CLAMP_TO_EDGE);
        GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D,GLES30.GL_TEXTURE_WRAP_T,GLES30.GL_CLAMP_TO_EDGE);
        if(uploaded)GLUtils.texSubImage2D(GLES30.GL_TEXTURE_2D,0,0,0,bitmap);
        else{GLUtils.texImage2D(GLES30.GL_TEXTURE_2D,0,bitmap,0);uploaded=true;}
        previous=text;
    }
    private int get(int key){GLES30.glGetIntegerv(key,saved,0);return saved[0];}
    private static void enabled(int key,boolean value){if(value)GLES30.glEnable(key);else GLES30.glDisable(key);}
    void draw(String text)throws IOException{
        if(text==null||text.isEmpty())return;
        // Preserve the state of the native renderer for the next frame.
        int oldProgram=get(GLES30.GL_CURRENT_PROGRAM),oldVao=get(GLES30.GL_VERTEX_ARRAY_BINDING),
            oldActive=get(GLES30.GL_ACTIVE_TEXTURE),oldDraw=get(GLES30.GL_DRAW_FRAMEBUFFER_BINDING),
            oldSrcRgb=get(GLES30.GL_BLEND_SRC_RGB),oldDstRgb=get(GLES30.GL_BLEND_DST_RGB),
            oldSrcAlpha=get(GLES30.GL_BLEND_SRC_ALPHA),oldDstAlpha=get(GLES30.GL_BLEND_DST_ALPHA),
            oldEqRgb=get(GLES30.GL_BLEND_EQUATION_RGB),oldEqAlpha=get(GLES30.GL_BLEND_EQUATION_ALPHA);
        GLES30.glGetIntegerv(GLES30.GL_VIEWPORT,saved,0);int x=saved[0],y=saved[1],w=saved[2],h=saved[3];
        boolean blend=GLES30.glIsEnabled(GLES30.GL_BLEND),depth=GLES30.glIsEnabled(GLES30.GL_DEPTH_TEST),
            cull=GLES30.glIsEnabled(GLES30.GL_CULL_FACE),scissor=GLES30.glIsEnabled(GLES30.GL_SCISSOR_TEST);
        GLES30.glActiveTexture(GLES30.GL_TEXTURE0);int oldTexture=get(GLES30.GL_TEXTURE_BINDING_2D);
        int oldSampler=get(GLES30.GL_SAMPLER_BINDING),oldUnpack=get(GLES30.GL_PIXEL_UNPACK_BUFFER_BINDING);
        try{
            initialize();
            GLES30.glBindFramebuffer(GLES30.GL_DRAW_FRAMEBUFFER,0);GLES30.glViewport(0,0,width,height);
            GLES30.glDisable(GLES30.GL_DEPTH_TEST);GLES30.glDisable(GLES30.GL_CULL_FACE);GLES30.glDisable(GLES30.GL_SCISSOR_TEST);
            GLES30.glEnable(GLES30.GL_BLEND);GLES30.glBlendEquation(GLES30.GL_FUNC_ADD);
            GLES30.glBlendFunc(GLES30.GL_ONE,GLES30.GL_ONE_MINUS_SRC_ALPHA);
            GLES30.glBindSampler(0,0);GLES30.glBindBuffer(GLES30.GL_PIXEL_UNPACK_BUFFER,0);GLES30.glBindTexture(GLES30.GL_TEXTURE_2D,texture[0]);
            if(!uploaded||!text.equals(previous))upload(text);
            GLES30.glUseProgram(program);GLES30.glBindVertexArray(vao[0]);GLES30.glUniform1i(samplerLocation,0);
            GLES30.glUniform4f(rectLocation,-1f+2f*margin/width,1f-2f*margin/height,2f*bitmapWidth/width,2f*bitmapHeight/height);
            GLES30.glDrawArrays(GLES30.GL_TRIANGLE_STRIP,0,4);
            if(GLES30.glGetError()!=GLES30.GL_NO_ERROR)throw new IOException("Replay HUD rendering failed");
        }finally{
            GLES30.glBindTexture(GLES30.GL_TEXTURE_2D,oldTexture);GLES30.glBindSampler(0,oldSampler);GLES30.glBindBuffer(GLES30.GL_PIXEL_UNPACK_BUFFER,oldUnpack);GLES30.glActiveTexture(oldActive);
            GLES30.glUseProgram(oldProgram);GLES30.glBindVertexArray(oldVao);GLES30.glBindFramebuffer(GLES30.GL_DRAW_FRAMEBUFFER,oldDraw);GLES30.glViewport(x,y,w,h);
            GLES30.glBlendEquationSeparate(oldEqRgb,oldEqAlpha);GLES30.glBlendFuncSeparate(oldSrcRgb,oldDstRgb,oldSrcAlpha,oldDstAlpha);
            enabled(GLES30.GL_BLEND,blend);enabled(GLES30.GL_DEPTH_TEST,depth);enabled(GLES30.GL_CULL_FACE,cull);enabled(GLES30.GL_SCISSOR_TEST,scissor);
        }
    }
    @Override public void close(){
        if(bitmap!=null){bitmap.recycle();bitmap=null;canvas=null;}
        if(texture[0]!=0){GLES30.glDeleteTextures(1,texture,0);texture[0]=0;}
        if(vao[0]!=0){GLES30.glDeleteVertexArrays(1,vao,0);vao[0]=0;}
        if(program!=0){GLES30.glDeleteProgram(program);program=0;}
    }
}
