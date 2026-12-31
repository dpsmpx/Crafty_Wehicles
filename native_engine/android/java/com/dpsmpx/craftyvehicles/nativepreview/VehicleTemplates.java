package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.Arrays;

// Data and filtering independent of Activity and Android widgets.
final class VehicleTemplates {
    private VehicleTemplates() {}
    static final String[] TEMPLATE_NAMES={"Six-wheel rover","Tow truck","Cargo carrier","Mobile lifting crane","Pulse rover","Orb rover","Armed tow truck","Compact four-wheel car","Off-road rover","Cooled electric rover","Eight-wheel heavy hauler","Patrol rover","Experimental sprung bogie","Experimental independent rear suspension","Experimental guided steering","Tracked rover"};
    static final String[] TEMPLATE_IDS={"rover","tow","carrier","crane","pulse_rover","orb_rover","armed_tow","compact","offroad","electric","heavy_hauler","patrol_rover","sprung_bogie","independent_rear","guided_steering","tracked_rover"};
    static final String[] TEMPLATE_CATEGORIES={"All templates","Road and off-road","Freight and recovery","Combat and armor","Power and electricity"};
    static final int[] TEMPLATE_GROUPS={1,2,2,2,3,3,3,1,1,4,2,3,1,1,1,1};
    static int index(String id){return Arrays.asList(TEMPLATE_IDS).indexOf(id);}
    static List<Integer> matching(int category,String search,boolean russian){return new SearchIndex(russian).matching(category,search);}
    static final class SearchIndex {
        private final String[] haystacks=new String[TEMPLATE_IDS.length],labels=new String[TEMPLATE_IDS.length];
        SearchIndex(boolean russian){
            for(int i=0;i<TEMPLATE_IDS.length;i++){
                String name=UiLanguage.text(TEMPLATE_NAMES[i],russian);
                haystacks[i]=(TEMPLATE_IDS[i]+" "+TEMPLATE_NAMES[i]+" "+name).toLowerCase(Locale.ROOT);
                labels[i]=name+"  ·  "+UiLanguage.text(TEMPLATE_CATEGORIES[TEMPLATE_GROUPS[i]],russian);
            }
        }
        String label(int index){return labels[index];}
        List<Integer> matching(int category,String search){
            String query=search.trim().toLowerCase(Locale.ROOT);
            List<Integer> visible=new ArrayList<>();
            for(int i=0;i<TEMPLATE_IDS.length;i++){
                if(category!=0&&TEMPLATE_GROUPS[i]!=category)continue;
                if(haystacks[i].contains(query))visible.add(i);
            }
            return visible;
        }
    }
}
