package com.dpsmpx.craftyvehicles.nativepreview;

import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Date;
import java.util.List;
import java.util.Locale;
import java.util.TimeZone;

// Dialog-scoped presentation snapshot. Storage and UI actions keep their
// existing ownership; no Activity, archive payload or global cache is held.
final class ReplayLibraryModel {
    final List<ReplayStore.Entry> favorites, recent;
    final int count;
    final long totalBytes;
    private final SimpleDateFormat date;

    ReplayLibraryModel(List<ReplayStore.Entry> rows,Locale locale,TimeZone zone){
        ArrayList<ReplayStore.Entry> favoriteRows=new ArrayList<>(),recentRows=new ArrayList<>();
        long bytes=0;
        for(ReplayStore.Entry entry:rows){
            (entry.favorite?favoriteRows:recentRows).add(entry);
            bytes+=entry.bytes;
        }
        favorites=Collections.unmodifiableList(favoriteRows);
        recent=Collections.unmodifiableList(recentRows);
        count=rows.size();
        totalBytes=bytes;
        date=new SimpleDateFormat("yyyy-MM-dd HH:mm",locale);
        date.setTimeZone(zone);
    }

    List<ReplayStore.Entry> group(boolean favorite){return favorite?favorites:recent;}
    String metadata(ReplayStore.Entry entry){
        return date.format(new Date(entry.modified))+" · "+ReplayStatus.clock(entry.duration)+" · "+size(entry.bytes);
    }
    static String size(long bytes){
        if(bytes<1024)return bytes+" B";
        return String.format(Locale.ROOT,"%.1f %s",bytes>=1048576?bytes/1048576.0:bytes/1024.0,bytes>=1048576?"MiB":"KiB");
    }
}
