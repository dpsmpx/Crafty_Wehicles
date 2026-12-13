package com.dpsmpx.craftyvehicles.nativepreview;

import java.text.DateFormat;
import java.util.ArrayList;
import java.util.Date;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

// One immutable library snapshot per dialog. No I/O or Android dependency.
final class LibraryBrowserModel {
    final NamedLibrary data;
    final long payloadBytes;
    private final Map<Integer,String> labels=new HashMap<>();
    private final DateFormat date;
    private final ArrayList<NamedLibrary.Entry> visible=new ArrayList<>();
    LibraryBrowserModel(NamedLibrary data,DateFormat date){
        this.data=data;this.date=date;payloadBytes=data.payloadBytes();
    }
    boolean refresh(String query,boolean favorites,int sort){
        NamedLibrary.Sort[] options=NamedLibrary.Sort.values();
        List<NamedLibrary.Entry> next=data.search(query,favorites,options[sort>=0&&sort<options.length?sort:0]);
        if(visible.equals(next))return false;
        visible.clear();visible.addAll(next);return true;
    }
    int size(){return visible.size();}
    NamedLibrary.Entry entry(int position){return visible.get(position);}
    String label(int position){
        NamedLibrary.Entry e=entry(position);
        String cached=labels.get(e.id);
        if(cached==null){
            cached=(e.favorite?"★ ":"")+e.name+"  #"+e.id+"\n"+date.format(new Date(e.modified))+" · "+e.size()+" B";
            labels.put(e.id,cached);
        }
        return cached;
    }
}
