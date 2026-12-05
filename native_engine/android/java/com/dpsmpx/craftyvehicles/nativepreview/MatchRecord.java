package com.dpsmpx.craftyvehicles.nativepreview;

// Validated display input from the same authoritative local result used for saving.
final class MatchRecord {
    final String outcome;
    final long ticks,activations,contacts,services;
    private MatchRecord(String outcome,long ticks,long activations,long contacts,long services){
        this.outcome=outcome;this.ticks=ticks;this.activations=activations;this.contacts=contacts;this.services=services;
    }
    static MatchRecord parse(String row){
        if(row==null||row.length()>160)return null;
        String[] p=row.split("\t",-1);
        if(p.length!=5||(!p[0].equals("WIN")&&!p[0].equals("LOSS")&&!p[0].equals("DRAW")))return null;
        try{
            long ticks=Long.parseLong(p[1]),activations=Long.parseLong(p[2]),contacts=Long.parseLong(p[3]),services=Long.parseLong(p[4]);
            if(ticks<0||ticks>72000||activations<0||contacts<0||services<0)return null;
            return new MatchRecord(p[0],ticks,activations,contacts,services);
        }catch(NumberFormatException ex){return null;}
    }
}
