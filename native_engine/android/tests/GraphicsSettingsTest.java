package com.dpsmpx.craftyvehicles.nativepreview;
public final class GraphicsSettingsTest {
    static void check(boolean v){if(!v)throw new AssertionError();}
    public static void main(String[] args){
        check(GraphicsSettings.defaults().matchingPreset()==GraphicsSettings.BASE);
        for(int i=0;i<=GraphicsSettings.MAXIMUM;i++)check(GraphicsSettings.preset(i).matchingPreset()==i);
        check(GraphicsSettings.preset(0).scale==50&&GraphicsSettings.preset(1).scale==75);
        check(GraphicsSettings.preset(3).scale==100&&GraphicsSettings.preset(3).coil&&GraphicsSettings.preset(3).material);
        check(new GraphicsSettings(-1,false,true,false).scale==50);
        check(new GraphicsSettings(999,true,false,false).scale==100);
        check(new GraphicsSettings(81,false,true,true).matchingPreset()==-1);
        check(GraphicsSettings.preset(-1).matchingPreset()==GraphicsSettings.BASE);
        check(GraphicsSettings.preset(99).matchingPreset()==GraphicsSettings.BASE);
        check(!GraphicsSettings.defaults().material&&!GraphicsSettings.defaults().coil&&!GraphicsSettings.defaults().models);
        GraphicsSettings detailed=new GraphicsSettings(100,true,false,false,false,false,100,0,true);
        check(detailed.models&&detailed.matchingPreset()==GraphicsSettings.BASE);
        check(detailed.vegetation==GraphicsSettings.VEGETATION_AUTO);
        check(new GraphicsSettings(100,true,false,false,false,false,100,0,false,0).vegetation==GraphicsSettings.VEGETATION_OFF);
        check(new GraphicsSettings(100,true,false,false,false,false,100,0,false,2).vegetation==GraphicsSettings.VEGETATION_FULL);
        check(new GraphicsSettings(100,true,false,false,false,false,100,0,false,99).vegetation==GraphicsSettings.VEGETATION_AUTO);
        check(GraphicsSettings.preset(GraphicsSettings.MAXIMUM).fxaa&&GraphicsSettings.preset(GraphicsSettings.MAXIMUM).texture);
        check(!GraphicsSettings.preset(GraphicsSettings.HIGH).fxaa);
        check(GraphicsSettings.preset(GraphicsSettings.MAXIMUM).msaa==4);
        check(GraphicsSettings.preset(GraphicsSettings.HIGH).msaa==0);
        check(new GraphicsSettings(100,true,false,false,false,false,100,2).matchingPreset()==-1);
        check(new GraphicsSettings(100,true,false,false,false,false,100,8).msaa==0);
        check(new GraphicsSettings(100,true,false,false,false,false,200).brightness==120);
        check(new GraphicsSettings(100,true,false,false,false,false,0).brightness==80);
        check(new GraphicsSettings(100,true,false,false,false,false,85).matchingPreset()==GraphicsSettings.BASE);
        check(new GraphicsSettings(100,true,false,false,true,false,100).matchingPreset()==-1);
        check(UiLanguage.text("Surface texture",true).equals("Текстура поверхности"));
        check(UiLanguage.text("Graphics quality",true).equals("Качество графики"));
        check(UiLanguage.text("Graphics quality",false).equals("Graphics quality"));
    }
}
