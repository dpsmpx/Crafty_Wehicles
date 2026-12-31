package com.dpsmpx.craftyvehicles.nativepreview;

public final class VehicleTemplatesTest {
    private static void check(boolean ok){if(!ok)throw new AssertionError();}
    public static void main(String[] args){
        check(VehicleTemplates.TEMPLATE_IDS.length==VehicleTemplates.TEMPLATE_NAMES.length);
        check(VehicleTemplates.TEMPLATE_IDS.length==VehicleTemplates.TEMPLATE_GROUPS.length);
        check(new java.util.HashSet<>(java.util.Arrays.asList(VehicleTemplates.TEMPLATE_IDS)).size()==VehicleTemplates.TEMPLATE_IDS.length);
        for(int group:VehicleTemplates.TEMPLATE_GROUPS)check(group>0&&group<VehicleTemplates.TEMPLATE_CATEGORIES.length);
        check(VehicleTemplates.matching(0,"",false).size()==16);
        int tracked=VehicleTemplates.index("tracked_rover");
        check(tracked>=0&&VehicleTemplates.matching(1,"гусенич",true).contains(tracked));
        check(VehicleTemplates.matching(1,"tracked rover",false).contains(tracked));
        int bogie=VehicleTemplates.index("sprung_bogie");check(bogie>=0);
        check(VehicleTemplates.matching(1,"  SPRUNG_BOGIE ",false).contains(bogie));
        check(VehicleTemplates.matching(1,"тележка",true).contains(bogie));
        check(!VehicleTemplates.matching(2,"sprung_bogie",false).contains(bogie));
        int independent=VehicleTemplates.index("independent_rear");
        check(independent>=0&&VehicleTemplates.matching(1,"independent_rear",false).contains(independent));
        check(VehicleTemplates.matching(1,"независимая задняя",true).contains(independent));
        check(!VehicleTemplates.matching(3,"independent_rear",false).contains(independent));
        int guided=VehicleTemplates.index("guided_steering");
        check(guided>=0&&VehicleTemplates.matching(1,"guided_steering",false).contains(guided));
        check(VehicleTemplates.matching(1,"управляемая независимая",true).contains(guided));
        check(!VehicleTemplates.matching(2,"guided_steering",false).contains(guided));
        check(VehicleTemplates.index("missing")==-1);
        check(ReportText.briefNumber("1.234").equals("1.23"));
        try{ReportText.briefNumber("NaN");throw new AssertionError();}catch(NumberFormatException expected){}
        check(ReportText.localizedDesignReport("Mass: 5 kg\nUnknown label",false).equals("Mass: 5 kg\nUnknown label"));
        check(ReportText.localizedDesignReport("Mass: 5 kg",true).equals(UiLanguage.text("Mass",true)+": 5 kg"));
    }
}
