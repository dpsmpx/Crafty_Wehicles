package com.dpsmpx.craftyvehicles.nativepreview;

// Validated display input from the same authoritative local result used for saving.
final class MatchRecord {
    final String outcome;
    final long ticks,activations,contacts,services;
    final String race;
    final int checkpoints,rivalCheckpoints,gates;
    final long finish,rivalFinish;
    private MatchRecord(String outcome,long ticks,long activations,long contacts,long services){
        this.outcome=outcome;this.ticks=ticks;this.activations=activations;this.contacts=contacts;this.services=services;
        race="";checkpoints=rivalCheckpoints=gates=0;finish=rivalFinish=0;
    }
    private MatchRecord(String race,String outcome,long ticks,int checkpoints,int rivalCheckpoints,int gates,long finish,long rivalFinish){
        this.race=race;this.outcome=outcome;this.ticks=ticks;this.checkpoints=checkpoints;this.rivalCheckpoints=rivalCheckpoints;
        this.gates=gates;this.finish=finish;this.rivalFinish=rivalFinish;activations=contacts=services=0;
    }
    boolean racing(){return !race.isEmpty();}
    boolean circuit(){return race.equals("circuit");}
    int laps(){return circuit()?checkpoints/4:0;}
    int rivalLaps(){return circuit()?rivalCheckpoints/4:0;}
    String racePrefix(){return racing()?"ai_race_"+race+"_":"";}
    static String raceLabel(String mode){return mode.equals("sprint")?"Sprint race vs AI":mode.equals("slalom")?"Slalom race vs AI":mode.equals("mixed")?"Mixed-surface race vs AI":"Circuit race vs AI";}
    private static boolean outcome(String value){return value.equals("WIN")||value.equals("LOSS")||value.equals("DRAW");}
    private static MatchRecord parseRace(String[] p){
        if(p.length!=8||!p[0].equals("RACE1")||!outcome(p[2]))return null;
        int gates=p[1].equals("sprint")?3:(p[1].equals("slalom")||p[1].equals("mixed"))?5:p[1].equals("circuit")?12:0;
        if(gates==0)return null;
        try{
            long ticks=Long.parseLong(p[3]),finish=Long.parseLong(p[6]),rival=Long.parseLong(p[7]);
            int done=Integer.parseInt(p[4]),other=Integer.parseInt(p[5]);
            if(ticks<1||ticks>21600||done<0||done>gates||other<0||other>gates||finish<0||finish>ticks||rival<0||rival>ticks||
                (done==gates)!=(finish>0)||(other==gates)!=(rival>0))return null;
            if(finish>0||rival>0){
                String expected=finish==rival?"DRAW":rival==0||(finish>0&&finish<rival)?"WIN":"LOSS";
                if(!p[2].equals(expected)||Math.max(finish,rival)!=ticks)return null;
            }
            return new MatchRecord(p[1],p[2],ticks,done,other,gates,finish,rival);
        }catch(NumberFormatException ex){return null;}
    }
    // Session-local drill feedback is never parsed as a career receipt.
    static final class Attempt {
        final String outcome;
        final int ticks,shots,hits,firstHit,health,rivals,secured,positions;
        private Attempt(String[] p){
            outcome=p[0];ticks=Integer.parseInt(p[1]);shots=Integer.parseInt(p[2]);hits=Integer.parseInt(p[3]);
            firstHit=Integer.parseInt(p[4]);health=Integer.parseInt(p[5]);rivals=Integer.parseInt(p[6]);
            secured=p.length==9?Integer.parseInt(p[7]):0;
            positions=p.length==9?Integer.parseInt(p[8]):0;
        }
        static Attempt parse(String row,int maxRivals){
            String[] p=row.split("\t",-1);
            if((p.length!=7&&p.length!=9)||!outcome(p[0]))return null;
            try{
                Attempt a=new Attempt(p);
                if(a.ticks<1||a.ticks>14400||a.shots<0||a.shots>a.ticks||a.hits<0||a.hits>a.shots||
                    a.firstHit<0||a.firstHit>a.ticks||(a.firstHit==0)!=(a.hits==0)||
                    a.health<0||a.health>100||a.rivals<0||a.rivals>maxRivals||
                    a.secured<0||a.secured>a.positions||a.positions>6||(p.length==9&&a.positions<1)||
                    (a.outcome.equals("WIN")&&a.secured!=a.positions))return null;
                return a;
            }catch(NumberFormatException ex){return null;}
        }
        String accuracy(){return shots==0?"—":Math.round(100.0*hits/shots)+"%";}
        String tip(String drill){
            boolean win=outcome.equals("WIN");
            if(secured<positions)return "Reach the marked circle and break line of sight for 0.75 s. An orange ring means you are spotted.";
            if(win&&drill.equals("survive"))return "Survived. Try a longer round or a more aggressive rival.";
            if(win&&drill.equals("eliminate"))return "All rivals eliminated. Try a shorter round.";
            if(drill.equals("corner")&&win&&health==100)return "Clean win. Try a faster opponent reaction.";
            if(drill.equals("ffa")&&win)return "Last survivor. Try a different mix of rivals.";
            if(!win&&shots==0)return "Lock a visible rival and tap Fire when the guide turns green.";
            if(hits<shots)return "Check the barrel marker and wait for a clear shot.";
            if(drill.equals("corner"))return "Reverse behind the wall as soon as you fire.";
            if(drill.equals("ffa")||drill.equals("survive")||drill.equals("eliminate"))return "Use cover to face one rival at a time.";
            return win?"Try to win faster with the same number of shots.":"Keep the target locked and change direction while reloading.";
        }
    }
    static MatchRecord parse(String row){
        if(row==null||row.length()>160)return null;
        String[] p=row.split("\t",-1);
        if(p[0].equals("RACE1"))return parseRace(p);
        if(p.length!=5||!outcome(p[0]))return null;
        try{
            long ticks=Long.parseLong(p[1]),activations=Long.parseLong(p[2]),contacts=Long.parseLong(p[3]),services=Long.parseLong(p[4]);
            if(ticks<0||ticks>72000||activations<0||contacts<0||services<0)return null;
            return new MatchRecord(p[0],ticks,activations,contacts,services);
        }catch(NumberFormatException ex){return null;}
    }
}
