package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;
public final class HudGlyphTest {
    private static void check(boolean ok){if(!ok)throw new AssertionError();}
    public static void main(String[] args){
        Set<String> shapes=new HashSet<>();
        for(HudGlyph icon:HudGlyph.values()){
            check(shapes.add(Arrays.deepToString(icon.strokes)));
            for(int[] line:icon.strokes){
                check(line.length>=4&&line.length%2==0);
                for(int point:line)check(point>=1&&point<=22);
            }
        }
        for(String key:new String[]{"Menu","Garage","Start run","Vehicle editor","Camera","Details","LEFT","RIGHT","DRIVE","REV","BRAKE","Equipment","Fire pulse","Fleet","Game actions","Parts","Tools","Selection","Properties","Workspace","Map studio","Transform","Placement coordinates","Undo","Redo"})
            check(HudGlyph.forKey(key)!=null);
        for(String key:new String[]{"Confirm deletion","Cancel deletion","Confirm transform","Cancel transform","Confirm placement","Cancel placement","Delete selection","Map tools","unknown"})check(HudGlyph.forKey(key)==null);
        check(HudGlyph.occupiedDp(4)==208&&HudGlyph.occupiedDp(3)==156&&HudGlyph.occupiedDp(0)==0);
        check(HudGlyph.stackHeader(320)&&!HudGlyph.stackHeader(640)&&!HudGlyph.stackHeader(360));
        check(HudGlyph.forKey("DRIVE")!=HudGlyph.forKey("REV")&&HudGlyph.forKey("LEFT")!=HudGlyph.forKey("RIGHT"));
        for(String key:new String[]{"Decrease selected control size","Increase selected control size","Reload selected group","Gear +","Gear -","Attach nearest cargo","Reel in 1 m","Pay out 1 m","Stop","Release cargo","Group 1"})check(HudGlyph.forKey(key)!=null);
        for(String key:new String[]{"Expand parts catalog","Collapse parts catalog","Close parts catalog"})check(HudGlyph.forKey(key)!=null);
        for(String key:new String[]{"Select","Node / face port","New connection","Placement settings","Rotate placement","Toggle construction grid","Construction layer up","Construction layer down"})check(HudGlyph.forKey(key)!=null);
        for(String key:new String[]{"Move tool left","Move tool right","Raise terrain","Lower terrain","Level terrain","Surface brush","Toggle terrain grid","Fit map","Vehicle spawn","Checkpoint"})check(HudGlyph.forKey(key)!=null);
        for(String key:new String[]{"Previous equipment page","Next equipment page","Close on cargo","Minimum","Middle","Maximum","Hold position","Aim left","Aim right","Center aim"})check(HudGlyph.forKey(key)!=null);
        for(String key:new String[]{"Gunner sight","Exit scope","Lock target","Release target","Aim with camera","Use manual aim"})check(HudGlyph.forKey(key)!=null);
        check(HudGlyph.forKey("Lock target")!=HudGlyph.forKey("Release target"));
        check(HudGlyph.forKey("Equipment pages")!=null);
        System.out.println("HUD glyph mapping and geometry passed");
    }
}
