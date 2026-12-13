package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import java.util.function.Function;
import java.util.function.IntConsumer;

// UI-thread dialog. The Activity retains all storage and lifecycle gates.
final class LibraryBrowserDialog {
    private LibraryBrowserDialog(){}
    static final class State {
        final String[] search={"",""};
        final boolean[] favorites={false,false};
        final int[] sort={0,0};
    }
    interface Buttons {Button create(String key,Runnable action,boolean primary);}
    private static int dp(Activity host,float v){return Math.round(v*host.getResources().getDisplayMetrics().density);}
    static void show(Activity host,boolean maps,NamedLibrary data,State state,
                     Function<String,String> translate,Function<String[],String[]> labels,Buttons buttons,
                     IntConsumer open,Runnable saveAction,Runnable importAction,Runnable toolsAction){
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(host,12),dp(host,8),dp(host,12),dp(host,8));
        final int kind=maps?1:0;
        EditText search=new EditText(host);search.setSingleLine(true);search.setHint(translate.apply("Search saved designs"));search.setText(state.search[kind]);form.addView(search);
        LinearLayout filters=new LinearLayout(host);filters.setGravity(Gravity.CENTER_VERTICAL);
        CheckBox favorites=new CheckBox(host);favorites.setText(translate.apply("Favorites"));favorites.setChecked(state.favorites[kind]);filters.addView(favorites,new LinearLayout.LayoutParams(0,-2,1));
        Spinner order=new Spinner(host);order.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,labels.apply(new String[]{"Newest first","Oldest first","Name A–Z","Largest first"})));
        order.setSelection(state.sort[kind]);order.setContentDescription(translate.apply("Sort designs"));filters.addView(order,new LinearLayout.LayoutParams(0,-2,1));form.addView(filters);
        TextView count=new TextView(host);count.setTextColor(CvPalette.MUTED);form.addView(count);
        ListView list=new ListView(host);form.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        final LibraryBrowserModel browser=new LibraryBrowserModel(data,java.text.DateFormat.getDateTimeInstance(java.text.DateFormat.SHORT,java.text.DateFormat.SHORT));
        android.widget.BaseAdapter rows=new android.widget.BaseAdapter(){
            public int getCount(){return browser.size();}
            public Object getItem(int i){return browser.entry(i);}
            public long getItemId(int i){return browser.entry(i).id;}
            public boolean hasStableIds(){return true;}
            public View getView(int i,View old,android.view.ViewGroup parent){
                View row=old!=null?old:host.getLayoutInflater().inflate(android.R.layout.simple_list_item_1,parent,false);
                ((TextView)row.findViewById(android.R.id.text1)).setText(browser.label(i));return row;
            }
        };list.setAdapter(rows);
        TextView empty=new TextView(host);empty.setTextColor(CvPalette.MUTED);empty.setGravity(Gravity.CENTER);empty.setPadding(dp(host,8),dp(host,8),dp(host,8),dp(host,8));
        form.addView(empty,new LinearLayout.LayoutParams(-1,-2));list.setEmptyView(empty);
        empty.setText(translate.apply(data.entries().isEmpty()?"No saved designs":"No matching designs"));
        final String countSuffix=" / "+data.entries().size()+" · "+NamedLibrary.MAX_ENTRIES+" "+translate.apply("maximum entries")+"\n"+translate.apply("Saved JSON payload")+": "+browser.payloadBytes+" B";
        Runnable refresh=()->{
            state.search[kind]=search.getText().toString();state.favorites[kind]=favorites.isChecked();state.sort[kind]=Math.max(0,order.getSelectedItemPosition());
            if(browser.refresh(state.search[kind],state.favorites[kind],state.sort[kind]))rows.notifyDataSetChanged();
            String summary=browser.size()+countSuffix;
            if(!summary.contentEquals(count.getText()))count.setText(summary);
        };
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){refresh.run();}
            public void afterTextChanged(android.text.Editable e){}
        });
        favorites.setOnCheckedChangeListener((b,checked)->refresh.run());
        order.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            @Override public void onItemSelected(AdapterView<?> parent,View child,int position,long id){refresh.run();}
            @Override public void onNothingSelected(AdapterView<?> parent){}
        });
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(translate.apply(maps?"Map library":"Vehicle library")).setView(form).setNegativeButton(translate.apply("Close"),null).create();
        list.setOnItemClickListener((parent,v,position,id)->{
            if(position<0||position>=browser.size())return;
            int entry=browser.entry(position).id;dialog.dismiss();open.accept(entry);
        });
        LinearLayout actions=new LinearLayout(host);
        Button save=buttons.create(maps?"Save map as":"Save blueprint as",()->{dialog.dismiss();saveAction.run();},true);
        Button more=buttons.create("Library tools",()->{dialog.dismiss();toolsAction.run();},false);
        Button importFile=buttons.create("Import file",()->{dialog.dismiss();importAction.run();},false);
        actions.addView(save,new LinearLayout.LayoutParams(0,-2,1));actions.addView(importFile,new LinearLayout.LayoutParams(0,-2,1));actions.addView(more,new LinearLayout.LayoutParams(0,-2,1));form.addView(actions);
        refresh.run();dialog.show();
        if(dialog.getWindow()!=null){dialog.getWindow().setLayout(-1,-1);dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN);}
    }
}
