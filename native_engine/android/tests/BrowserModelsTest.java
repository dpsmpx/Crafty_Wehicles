package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;
import java.text.SimpleDateFormat;

public final class BrowserModelsTest {
    static void check(boolean ok,String message){if(!ok)throw new AssertionError(message);}
    public static void main(String[] args)throws Exception{
        PartCatalog catalog=PartCatalog.parse("block\tBlock\tStructure and cab\t1x1x1\t10\nwheel\tWheel\tDrive and wheels\t1x1x1\t2");
        int[] calls={0};
        PartCatalog.Translate translator=key->{calls[0]++;return key.equals("Wheel")?"Лёгкое колесо":key.equals("Block")?"Блок":key;};
        PartCatalog.SearchIndex index=catalog.prepare(translator);
        int prepared=calls[0];
        Set<String> favorites=new HashSet<>(Arrays.asList("block"));
        List<String> recent=Arrays.asList("wheel","block");
        for(int sort=0;sort<4;sort++)for(int category=0;category<PartCatalog.CATEGORIES.length;category++){
            for(String query:Arrays.asList("","  легкое  ","1x1","wheel drive")){
                List<PartCatalog.Part> expected=catalog.filter(category,query,favorites,recent,key->key.equals("Wheel")?"Лёгкое колесо":key.equals("Block")?"Блок":key,false,sort);
                check(index.filter(category,query,favorites,recent,false,sort).equals(expected),"prepared index parity");
            }
        }
        check(calls[0]==prepared,"no repeated translation");
        favorites.add("wheel");check(index.filter(1,"легкое",favorites,recent,true,0).size()==1,"live favorites");
        check(catalog.prepare(key->key).filter(0,"легкое",favorites,recent,false,0).isEmpty(),"language scope");
        byte[] payload={1,2,3};
        NamedLibrary original=new NamedLibrary(false).add("Alpha",payload,1).add("Бета",new byte[]{9},2);
        payload[0]=99;
        NamedLibrary renamed=original.rename(1,"Gamma",3).favorite(1,4);
        byte[] exported=renamed.find(1).bytes();exported[0]=77;
        check(original.find(1).bytes()[0]==1&&renamed.find(1).bytes()[0]==1,"immutable shared payload");
        check(original.find(1).name.equals("Alpha")&&!original.find(1).favorite,"metadata snapshot isolation");
        check(Arrays.equals(renamed.encode(),NamedLibrary.decode(renamed.encode(),false).encode()),"storage byte parity");
        SimpleDateFormat date=new SimpleDateFormat("yyyy-MM-dd",Locale.ROOT);
        LibraryBrowserModel browser=new LibraryBrowserModel(renamed,date);
        check(browser.payloadBytes==4&&browser.refresh("",false,0)&&browser.size()==2,"browser initial result");
        String label=browser.label(0);
        check(label.startsWith("★ Gamma")&&label==browser.label(0),"cached row label");
        check(!browser.refresh(" ",false,0),"unchanged result no update");
        check(browser.refresh("бета",false,0)&&browser.entry(0).id==2,"localized name search");
        check(browser.refresh("",true,0)&&browser.entry(0).id==1&&label==browser.label(0),"favorite filter reuses label");
        check(browser.refresh("",false,1)&&browser.entry(0).id==2,"sort change");
        VehicleTemplates.SearchIndex templates=new VehicleTemplates.SearchIndex(true);
        int bogie=VehicleTemplates.index("sprung_bogie");
        check(templates.matching(1,"тележка").contains(bogie)&&templates.label(bogie).contains("тележка"),"template localized index");
        check(new VehicleTemplates.SearchIndex(false).matching(1,"тележка").isEmpty(),"template language isolation");
    }
}
