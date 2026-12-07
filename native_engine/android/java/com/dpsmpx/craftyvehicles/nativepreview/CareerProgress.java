package com.dpsmpx.craftyvehicles.nativepreview;

// Derived from existing local success totals. No stored unlock flags,
// paid advantages or authoritative network privileges.
final class CareerProgress {
    private CareerProgress(){}
    // Stable keys preserve the original three lesson preference flags.
    enum Lesson {
        DRIVE("drive","Drive and park","Drive through the first goal, then park in the second. Use DRIVE, LEFT/RIGHT and BRAKE."),
        REVERSE("reverse","Reverse and return","Reverse through the two rear markers, stop in the far bay, then drive back and park at the start."),
        STEERING("steering","Steer around obstacles","Drive around alternating barriers through the left and right markers, then park at the end."),
        CARGO("cargo","Attach and deliver cargo","Reverse toward the crate. Use Equipment to attach the winch, tow it to the goal, then stop and release."),
        TARGET("target","Target practice","Select group 1 in Game actions, align with the center target and use Fire pulse.");
        final String key,label,instructions;
        Lesson(String key,String label,String instructions){this.key=key;this.label=label;this.instructions=instructions;}
        static Lesson byKey(String key){for(Lesson l:values())if(l.key.equals(key))return l;return null;}
        static int completed(java.util.function.Predicate<String> read){
            int count=0;for(Lesson l:values())if(read.test(l.key))count++;return count;
        }
        static Lesson next(java.util.function.Predicate<String> read){
            for(Lesson l:values())if(!read.test(l.key))return l;return null;
        }
    }
    static int level(long completed){
        return completed>=10?3:completed>=3?2:completed>=1?1:0;
    }
    static String rank(long completed){
        switch(level(completed)){
            case 3:return "Expert";
            case 2:return "Specialist";
            case 1:return "Apprentice";
            default:return "Novice";
        }
    }
    static boolean challengeUnlocked(long completed){return completed>=3;}
    // A best time is absent until a positive, successful result is recorded.
    // Old aggregate totals cannot reconstruct personal bests.
    static long bestTime(long current,long ticks,boolean success){
        current=Math.max(0,current);
        if(!success||ticks<=0)return current;
        return current==0?ticks:Math.min(current,ticks);
    }
    static long bestScore(long current,long score,boolean success){
        return success?Math.max(Math.max(0,current),Math.max(0,score)):Math.max(0,current);
    }
    static int bestMedal(long gold,long silver,long bronze){
        return gold>0?3:silver>0?2:bronze>0?1:0;
    }
    static String time(long ticks){
        if(ticks<=0)return "—";
        long seconds=ticks/120;
        long hundredths=(ticks%120)*100/120;
        return seconds+"."+(hundredths<10?"0":"")+hundredths+" s";
    }
    static long attempts(long wins,long losses,long draws){
        return CareerRecord.add(CareerRecord.add(wins,losses),draws);
    }
    static String progress(long completed){
        int level=level(completed);
        if(level==3)return "Max rank | Challenge available";
        long next=level==2?10:level==1?3:1;
        return Math.max(0,completed)+"/"+next+" to next rank | "+(challengeUnlocked(completed)?"Challenge available":"Challenge unlock: 3");
    }
}
