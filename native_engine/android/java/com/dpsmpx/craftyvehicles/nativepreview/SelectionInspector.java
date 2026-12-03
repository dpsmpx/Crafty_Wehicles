package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.*;

final class SelectionInspector {
    static final int POSITION=1,BEAM_PROFILE=2,LOGIC=4,TUNING=8,FLEX_PROFILE=16;
    static final String[] FLEX_FIELDS={"Free length (m)","Stiffness","Damping","Force limit (N)","Break force (N)"};
    static int flexKind(String name){
        return "Spring".equals(name)?0:"Rope".equals(name)?1:"Damper".equals(name)?2:-1;
    }
    static boolean validFlex(int kind,double[] a){
        if(kind<0||kind>2||a==null||a.length!=5)return false;
        double[] low={0.05,0,0,0.01,0.01},high={100,1e7,1e6,1e8,1e9};
        for(int i=0;i<5;i++)if(!Double.isFinite(a[i])||a[i]<low[i]||a[i]>high[i])return false;
        return a[3]<=a[4]&&(kind==0?a[1]>0:kind==1?a[1]==0&&a[2]==0:a[1]==0&&a[2]>0);
    }
    double[] flexValues(){
        if(kind!=Kind.FLEX)return null;
        double[] values=new double[5];
        try{for(int i=0;i<5;i++)values[i]=Double.parseDouble(properties.getOrDefault(FLEX_FIELDS[i],""));}
        catch(NumberFormatException ex){return null;}
        return validFlex(flexKind(name),values)?values:null;
    }
    int[] endpoints(){
        String[] parts=properties.getOrDefault("Endpoint nodes","").split(" / ",-1);
        if(parts.length!=2)return null;
        try{
            int a=Integer.parseInt(parts[0]),b=Integer.parseInt(parts[1]);
            return a>0&&a<=100000000&&b>0&&b<=100000000&&a!=b?new int[]{a,b}:null;
        }catch(NumberFormatException ex){return null;}
    }
    static String numbers(double[] values){
        StringBuilder out=new StringBuilder();for(double n:values){if(out.length()>0)out.append(',');out.append(Double.toString(n));}return out.toString();
    }
    String flexPayload(double[] next){
        double[] old=flexValues();int[] ends=endpoints();int type=flexKind(name);
        if(!has(FLEX_PROFILE)||old==null||ends==null||!validFlex(type,next))throw new IllegalArgumentException("Invalid link parameters");
        return "["+id+","+type+","+ends[0]+","+ends[1]+","+numbers(old)+","+numbers(next)+"]";
    }
    enum Kind {NONE,GROUP,PART,NODE,PORT,BEAM,FLEX}
    final Kind kind;
    final int id,count,caps;
    final String name;
    final Map<String,String> properties;
    private SelectionInspector(Kind kind,int id,int count,int caps,String name,Map<String,String> props){
        this.kind=kind;this.id=id;this.count=count;this.caps=caps;this.name=name;this.properties=Collections.unmodifiableMap(new LinkedHashMap<>(props));
    }
    boolean has(int cap){return (caps&cap)!=0;}
    static SelectionInspector parse(String text){
        if(text==null||text.length()>4096)return null;
        String[] rows=text.split("\n",-1);
        if(rows.length<2||rows.length>16||!"INSPECTOR1".equals(rows[0]))return null;
        String[] h=rows[1].split("\t",-1);
        if(h.length!=5||h[4].isEmpty()||h[4].length()>128)return null;
        try{
            Kind k=Kind.valueOf(h[0]);int id=Integer.parseInt(h[1]),count=Integer.parseInt(h[2]),caps=Integer.parseInt(h[3]);
            if(id<0||id>100000000||count<0||count>512||caps<0||(caps&~31)!=0)return null;
            int allowed=k==Kind.PART?POSITION|LOGIC|TUNING:k==Kind.NODE?POSITION:k==Kind.BEAM?BEAM_PROFILE:k==Kind.FLEX?FLEX_PROFILE:0;
            if((caps&~allowed)!=0)return null;
            if(k==Kind.NONE?(id!=0||count!=0):k==Kind.GROUP?(id!=0||count==0):(id==0||count!=1))return null;
            LinkedHashMap<String,String> props=new LinkedHashMap<>();
            for(int i=2;i<rows.length;i++){
                String[] row=rows[i].split("\t",-1);
                if(row.length!=2||row[0].isEmpty()||row[0].length()>64||row[1].length()>128||props.put(row[0],row[1])!=null)return null;
            }
            if(k==Kind.BEAM){
                int mat=Integer.parseInt(props.get("Material")),section=Integer.parseInt(props.get("Section"));
                if(mat<0||mat>2||section<0||section>2)return null;
            }
            SelectionInspector result=new SelectionInspector(k,id,count,caps,h[4],props);
            if(result.has(FLEX_PROFILE)&&(result.flexValues()==null||result.endpoints()==null))return null;
            return result;
        }catch(IllegalArgumentException ex){return null;}
    }
    static int dockWidth(int width,int height){
        if(width<720||height<180)return 0;
        int panel=Math.min(340,Math.min(width*40/100,width-400));
        return panel>=280?panel:0;
    }
}
