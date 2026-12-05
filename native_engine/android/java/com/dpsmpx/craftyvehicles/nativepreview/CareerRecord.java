package com.dpsmpx.craftyvehicles.nativepreview;

// Local aggregate input only, not a leaderboard or entitlement format.
final class CareerRecord {
    final String category,outcome,mapId;
    final long ticks,score;
    final int medal,done,total;
    private CareerRecord(String category,String outcome,long ticks,int medal,int done,int total,long score,String mapId){
        this.category=category;this.outcome=outcome;this.ticks=ticks;this.medal=medal;this.done=done;this.total=total;this.score=score;this.mapId=mapId;
    }
    static CareerRecord parse(String row){
        if(row==null||row.length()>220)return null;
        String[] p=row.split("\\t",-1);if(p.length!=7&&p.length!=8)return null;
        String map=p.length==8?p[7]:"";
        if(p.length==8&&!CareerMapIndex.validId(map))return null;
        boolean training=p[0].equals("TRAINING");
        boolean racing=p[0].equals("RACING"),convoy=p[0].equals("CONVOY"),combined=p[0].equals("COMBINED");
        if(!training&&!racing&&!convoy&&!combined&&!p[0].equals("ENGINEERING")&&!p[0].equals("FREIGHT"))return null;
        if(racing!=CareerMapIndex.raceId(map)||convoy!=CareerMapIndex.convoyId(map))return null;
        if(combined&&!CareerMapIndex.combinedId(map))return null;
        if(!combined&&CareerMapIndex.officialCombinedId(map))return null;
        boolean success=p[1].equals("SUCCESS");
        if(!success&&!p[1].equals("FAILED")&&!p[1].equals("TIMEOUT"))return null;
        try{
            long ticks=Long.parseLong(p[2]),score=Long.parseLong(p[6]);
            int medal=Integer.parseInt(p[3]),done=Integer.parseInt(p[4]),total=Integer.parseInt(p[5]);
            if(ticks<1||ticks>10368000||score<0||score>1000000000L||medal<0||medal>3||
               total<1||total>(training?32:combined?96:64)||done<0||done>total||success!=(done==total))return null;
            if(training?medal!=0:score!=0||success!=(medal>0))return null;
            return new CareerRecord(p[0],p[1],ticks,medal,done,total,score,map);
        }catch(NumberFormatException e){return null;}
    }
    static long add(long current,long delta){
        current=Math.max(0,current);delta=Math.max(0,delta);
        return delta>Long.MAX_VALUE-current?Long.MAX_VALUE:current+delta;
    }
}
