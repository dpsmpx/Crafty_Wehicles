package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import java.util.function.*;

final class MapEditorDialogs extends EditorDialogUi {
    MapEditorDialogs(Activity host,Function<String,String> translate,Function<String[],String[]> labels,BooleanSupplier allowed,BiConsumer<String,String> command,Consumer<String> message,Runnable clearInput,Buttons buttons){
        super(host,translate,labels,allowed,command,message,clearInput,buttons);
    }
    private static String briefNumber(String number){return ReportText.briefNumber(number);}

    void mapLinksDialog(String raw,int selectedIndex){
        SelectionInspector.MapLinks model=SelectionInspector.MapLinks.parse(raw);
        if(model==null){editorMessage("Invalid map links");return;}
        clearInput();
        if(selectedIndex!=0){
            if(selectedIndex<=model.items.size())mapLinkSettings(model,model.items.get(selectedIndex-1));
            else editorMessage("Invalid map links");
            return;
        }
        String[] rows=new String[model.items.size()+1];rows[0]=tr("New map link");
        for(int i=0;i<model.items.size();i++){
            SelectionInspector.MapLinks.Item item=model.items.get(i);
            rows[i+1]="#"+item.index+" · "+tr(SelectionInspector.MapLinks.KINDS[item.kind])+" · #"+item.a+" ↔ "+(item.b==0?tr("World anchor"):"#"+item.b);
        }
        new AlertDialog.Builder(host).setTitle(tr("Map link inspector")).setItems(rows,(d,i)->{
            if(!allowed.getAsBoolean())return;
            if(i==0&&model.bodies.isEmpty()){editorMessage("Add a dynamic map object first");return;}
            mapLinkSettings(model,i==0?null:model.items.get(i-1));
        }).setNegativeButton(tr("Close"),null).setNeutralButton(tr("Refresh"),(d,w)->editCommand("map_links_ui","")).show();
    }

    void mapLinkSettings(SelectionInspector.MapLinks model,SelectionInspector.MapLinks.Item item){
        if(!allowed.getAsBoolean()||model.bodies.isEmpty())return;
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        TextView help=new TextView(host);help.setText(tr("Anchors are world coordinates. Only dynamic bodies and a fixed world anchor are supported."));form.addView(help);
        String[] aNames=new String[model.bodies.size()],bNames=new String[model.bodies.size()+1];bNames[0]=tr("World anchor");
        int aIndex=0,bIndex=model.bodies.size()>1?2:0;
        for(int i=0;i<model.bodies.size();i++){
            int id=model.bodies.get(i).id;aNames[i]="#"+id;bNames[i+1]="#"+id;
            if(item!=null&&item.a==id)aIndex=i;if(item!=null&&item.b==id)bIndex=i+1;
        }
        if(item!=null&&item.b==0)bIndex=0;
        TextView aLabel=new TextView(host);aLabel.setText(tr("Body A"));form.addView(aLabel);
        Spinner a=new Spinner(host);a.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,aNames));a.setSelection(aIndex);form.addView(a);
        TextView bLabel=new TextView(host);bLabel.setText(tr("Body B"));form.addView(bLabel);
        Spinner b=new Spinner(host);b.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,bNames));b.setSelection(bIndex);form.addView(b);
        Spinner kind=new Spinner(host);kind.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(SelectionInspector.MapLinks.KINDS)));kind.setSelection(item==null?1:item.kind);form.addView(kind);
        String[] labels={"Anchor A X (m)","Anchor A Y (m)","Anchor A Z (m)","Anchor B X (m)","Anchor B Y (m)","Anchor B Z (m)",
            "Rest length (m)","Stiffness","Damping","Maximum force","Break force"};
        double[] initial=new double[11];
        if(item!=null){System.arraycopy(item.anchors,0,initial,0,6);System.arraycopy(item.profile,0,initial,6,5);}
        else{
            double[] p=model.bodies.get(aIndex).center,q=bIndex==0?new double[]{Math.max(-1000,Math.min(1000,p[0]+1)),p[1],p[2]}:model.bodies.get(bIndex-1).center;
            System.arraycopy(p,0,initial,0,3);System.arraycopy(q,0,initial,3,3);
            initial[6]=Math.max(0.05,Math.min(100,Math.hypot(Math.hypot(p[0]-q[0],p[1]-q[1]),p[2]-q[2])));initial[9]=4000;initial[10]=8000;
        }
        EditText[] fields=new EditText[11];
        Button centers=menuButton("Use body centers",()->{
            double[] p=model.bodies.get(a.getSelectedItemPosition()).center;
            for(int j=0;j<3;j++)fields[j].setText(java.math.BigDecimal.valueOf(p[j]).stripTrailingZeros().toPlainString());
            int at=b.getSelectedItemPosition();
            if(at>0){double[] q=model.bodies.get(at-1).center;for(int j=0;j<3;j++)fields[j+3].setText(java.math.BigDecimal.valueOf(q[j]).stripTrailingZeros().toPlainString());}
        },false);form.addView(centers);
        for(int i=0;i<fields.length;i++){
            TextView label=new TextView(host);label.setText(tr(labels[i]));form.addView(label);
            EditText field=new EditText(host);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|(i<6?android.text.InputType.TYPE_NUMBER_FLAG_SIGNED:0));
            field.setText(java.math.BigDecimal.valueOf(initial[i]).stripTrailingZeros().toPlainString());form.addView(field);fields[i]=field;
        }
        kind.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> parent,View view,int i,long id){fields[7].setEnabled(i==0);fields[8].setEnabled(i!=1);}
            public void onNothingSelected(android.widget.AdapterView<?> parent){}
        });
        TextView note=new TextView(host);form.addView(note);ScrollView scroll=new ScrollView(host);scroll.addView(form);
        AlertDialog.Builder builder=new AlertDialog.Builder(host).setTitle(tr(item==null?"New map link":"Map link inspector")).setView(scroll).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null);
        if(item!=null)builder.setNeutralButton(tr("Delete"),null);
        AlertDialog dialog=builder.create();dialog.show();
        if(item!=null)dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(v->{
            new AlertDialog.Builder(host).setTitle(tr("Delete map link?")).setPositiveButton(tr("Delete"),(d,w)->{
                dialog.dismiss();if(allowed.getAsBoolean())editCommand("map_link_delete",model.deletion(item));
            }).setNegativeButton(tr("Cancel"),null).show();
        });
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                int type=kind.getSelectedItemPosition(),target=b.getSelectedItemPosition();
                double[] p=new double[6],f=new double[5];
                for(int i=0;i<6;i++)p[i]=Double.parseDouble(fields[i].getText().toString().trim());
                for(int i=0;i<5;i++)f[i]=i==1&&type!=0||i==2&&type==1?0:Double.parseDouble(fields[i+6].getText().toString().trim());
                String payload=model.payload(item==null?0:item.index,model.bodies.get(a.getSelectedItemPosition()).id,target==0?0:model.bodies.get(target-1).id,type,p,f);
                dialog.dismiss();editCommand("map_link_checked",payload);
            }catch(IllegalArgumentException ex){note.setText(tr("Invalid map links"));}
        });
    }

    void mapOperationDialog(String raw){
        EditorUiState.MapOperation m=EditorUiState.MapOperation.parse(raw);
        if(m==null){editorMessage("Invalid map operation");return;}
        clearInput();
        String kind=tr(new String[]{"Object","Bridge","Checkpoint"}[m.kind])+" #"+m.id;
        String dependencies=tr("Dependent links")+": "+m.links+" · "+tr("Dependent checkpoints")+": "+m.goals+" · "+tr("Targets")+": "+m.targets;
        if(m.operation.equals("erase")){
            new AlertDialog.Builder(host).setTitle(tr("Delete selection")).setMessage(kind+"\n"+dependencies+"\n"+tr("Delete this element and its dependent references? Undo is available."))
                .setPositiveButton(tr("Delete"),(d,w)->{if(allowed.getAsBoolean())editCommand("map_operation_checked",m.payload(0,0,0));})
                .setNegativeButton(tr("Cancel"),null).show();return;
        }
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        TextView help=new TextView(host);help.setText(kind+"\n"+dependencies+"\n"+tr("Copy preserves element properties. External links and dependent checkpoints are not copied. Checkpoint copies keep their cargo binding."));form.addView(help);
        EditText[] fields=new EditText[3];
        for(int i=0;i<3;i++){
            TextView label=new TextView(host);label.setText(tr(new String[]{"Offset X (m)","Offset Y (m)","Offset Z (m)"}[i]));form.addView(label);
            EditText field=new EditText(host);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
            field.setText(i==0?"5":"0");form.addView(field);fields[i]=field;
        }
        TextView note=new TextView(host);form.addView(note);
        ScrollView scroll=new ScrollView(host);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Duplicate map element")).setView(scroll).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                double[] offset=new double[3];for(int i=0;i<3;i++)offset[i]=Double.parseDouble(fields[i].getText().toString().trim());
                String payload=m.payload(offset[0],offset[1],offset[2]);dialog.dismiss();editCommand("map_operation_checked",payload);
            }catch(IllegalArgumentException ex){note.setText(tr("Invalid map operation"));}
        });
    }

    void mapGoalsDialog(String raw,int selectedId){
        String[] rows=raw.split("\\n",-1),header=rows[0].split("\\t",-1);
        if(header.length!=2)return;
        try{
            int count=Integer.parseInt(header[1]);if(count<0||count>64||rows.length!=count+2)return;
            String[] names=new String[count];String[][] values=new String[count][];
            for(int i=0;i<count;i++){
                values[i]=rows[i+1].split("\\t",-1);if(values[i].length!=9)return;
                String[] g=values[i];
                names[i]=(i+1)+" — "+("0".equals(g[0])?tr("Vehicle"):tr("Cargo / object")+" #"+g[0])+" ("+briefNumber(g[1])+", "+briefNumber(g[3])+")";
            }
            String[] cargo=rows[count+1].split("\\t",-1);
            if(cargo.length<1||cargo.length>129)return;
            if(selectedId!=0){
                if(selectedId<=count)goalSettings(header[0],count,selectedId-1,values[selectedId-1],cargo);
                else editorMessage("Invalid map selection");
                return;
            }
            AlertDialog.Builder list=new AlertDialog.Builder(host).setTitle(tr("Edit checkpoints")).setNegativeButton(tr("Close"),null);
            if(count==0)list.setMessage(tr("Add a checkpoint using the map tool first"));
            else list.setItems(names,(d,i)->goalSettings(header[0],count,i,values[i],cargo));
            list.show();
        }catch(NumberFormatException ignored){}
    }

    void goalSettings(String revision,int count,int index,String[] g,String[] cargo){
        if(!allowed.getAsBoolean())return;
        java.util.ArrayList<String> ids=new java.util.ArrayList<>(java.util.Arrays.asList(cargo));
        if(!ids.contains(g[0]))ids.add(g[0]); // preserve existing imported object/bridge goals
        String[] choices=new String[ids.size()];
        for(int i=0;i<choices.length;i++)choices[i]="0".equals(ids.get(i))?tr("Vehicle"):tr("Cargo / object")+" #"+ids.get(i);
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);
        TextView bodyLabel=new TextView(host);bodyLabel.setText(tr("Goal object"));form.addView(bodyLabel);
        Spinner body=new Spinner(host);body.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,choices));body.setSelection(ids.indexOf(g[0]));form.addView(body);
        TextView condLabel=new TextView(host);condLabel.setText(tr("Attachment condition"));form.addView(condLabel);
        Spinner condition=new Spinner(host);condition.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"Any attachment state","Must be attached","Must be released"})));
        condition.setSelection(Math.max(0,Math.min(2,Integer.parseInt(g[8]))));form.addView(condition);
        String[] positions=new String[count];for(int i=0;i<count;i++)positions[i]=Integer.toString(i+1);
        TextView orderLabel=new TextView(host);orderLabel.setText(tr("Checkpoint order"));form.addView(orderLabel);
        Spinner order=new Spinner(host);order.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,positions));order.setSelection(index);form.addView(order);
        String[] labels={"X (m)","Y (m)","Z (m)","Goal radius","Vertical tolerance","Maximum goal speed","Hold duration"};
        EditText[] fields=new EditText[labels.length];
        for(int i=0;i<labels.length;i++){
            TextView label=new TextView(host);label.setText(tr(labels[i]));form.addView(label);
            EditText field=new EditText(host);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
            field.setText(g[i+1]);form.addView(field);fields[i]=field;
        }
        ScrollView scroll=new ScrollView(host);scroll.addView(form);
        TextView note=new TextView(host);form.addView(note);
        double[] minimum={-1000,-100,-1000,0.1,0.1,0,0},maximum={1000,100,1000,100,100,100,60};
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Checkpoint settings")).setView(scroll)
            .setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                long selectedId=Long.parseLong(ids.get(body.getSelectedItemPosition()));
                int cond=condition.getSelectedItemPosition();
                if(selectedId==0&&cond!=0)throw new NumberFormatException();
                org.json.JSONArray args=new org.json.JSONArray().put(revision).put(index+1).put(order.getSelectedItemPosition()+1).put(selectedId);
                for(int i=0;i<fields.length;i++){
                    double n=Double.parseDouble(fields[i].getText().toString().trim());
                    if(!Double.isFinite(n)||n<minimum[i]||n>maximum[i])throw new NumberFormatException();
                    args.put(n);
                }
                args.put(cond);dialog.dismiss();editCommand("map_goal_set",args.toString());
            }catch(org.json.JSONException|NumberFormatException ex){note.setText(tr("Invalid goal settings"));}
        });
    }

    void heightBrush(String raw){
        if(!allowed.getAsBoolean())return;
        EditorUiState.HeightBrush data=EditorUiState.HeightBrush.parse(raw);if(data==null)return;
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);
        Spinner mode=new Spinner(host);mode.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"Raise terrain","Lower terrain","Level terrain"})));mode.setSelection(data.mode);form.addView(mode);
        Spinner radius=new Spinner(host);radius.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,new String[]{"1 × 1","3 × 3","5 × 5","7 × 7"}));radius.setSelection(data.radius);form.addView(radius);
        TextView stepLabel=new TextView(host);stepLabel.setText(tr("Height step (m)")+ " (0.1 … 2)");form.addView(stepLabel);
        EditText step=new EditText(host);step.setSingleLine(true);step.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);step.setText(Double.toString(data.step));form.addView(step);
        TextView levelLabel=new TextView(host);levelLabel.setText(tr("Level height (m)")+" (−20 … 20)");form.addView(levelLabel);
        EditText level=new EditText(host);level.setSingleLine(true);level.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);level.setText(Double.toString(data.level));form.addView(level);
        TextView note=new TextView(host);form.addView(note);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Height brush settings")).setView(form).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                String payload=EditorUiState.HeightBrush.payload(mode.getSelectedItemPosition(),radius.getSelectedItemPosition(),
                    Double.parseDouble(step.getText().toString().trim()),Double.parseDouble(level.getText().toString().trim()));
                dialog.dismiss();editCommand("map_height_config",payload);
            }catch(IllegalArgumentException ex){note.setText(tr("Invalid height brush"));}
        });
    }

    void surfaceBrush(String raw){
        if(!allowed.getAsBoolean())return;
        String[] parts=raw.split("\\t",-1);if(parts.length!=2)return;
        final int material,brush;try{material=Integer.parseInt(parts[0]);brush=Integer.parseInt(parts[1]);}catch(NumberFormatException ex){return;}
        if(material<0||material>5||brush<0||brush>3)return;
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);
        Spinner surface=new Spinner(host);surface.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"Asphalt","Grass","Gravel","Mud","Ice","Sand"})));surface.setSelection(material);form.addView(surface);
        Spinner radius=new Spinner(host);radius.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,new String[]{"1 × 1","3 × 3","5 × 5","7 × 7"}));radius.setSelection(brush);form.addView(radius);
        new AlertDialog.Builder(host).setTitle(tr("Surface brush")).setView(form).setPositiveButton(tr("Apply"),(d,w)->{
            if(allowed.getAsBoolean())editCommand("map_paint_config",new org.json.JSONArray().put(surface.getSelectedItemPosition()).put(radius.getSelectedItemPosition()).toString());
        }).setNegativeButton(tr("Cancel"),null).show();
    }

    void mapRulesDialog(String row){
        if(!allowed.getAsBoolean())return;
        String[] snapshot=row.split("\\t",-1);if(snapshot.length!=8||!snapshot[0].matches("[0-9]{1,20}"))return;
        final int goals;try{goals=Integer.parseInt(snapshot[1]);}catch(NumberFormatException ex){return;}
        if(goals<0||goals>64)return;
        String[] labels={"Time limit (seconds; 0 unlimited)","Max blocks + beams (0 unlimited)","Max mass (kg; 0 unlimited)",
            "Minimum block integrity (0 to 1)","Gold time (0 disabled)","Silver time (0 disabled)"};
        String[] bounds={"0 … 3600","0 … 1024","0 … 100000","0 … 1","0 … 3600","0 … 3600"};
        double[] maximum={3600,1024,100000,1,3600,3600};
        ScrollView scroll=new ScrollView(host);LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);scroll.addView(form);
        EditText[] fields=new EditText[6];
        for(int i=0;i<6;i++){
            TextView label=new TextView(host);label.setText(tr(labels[i])+"  ("+bounds[i]+")");form.addView(label);
            EditText field=new EditText(host);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|(i==1?0:android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL));
            field.setText(snapshot[i+2]);form.addView(field);fields[i]=field;
        }
        TextView note=new TextView(host);form.addView(note);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Contract rules")).setView(scroll)
            .setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                double[] next=new double[6];boolean enabled=false;
                for(int i=0;i<next.length;i++){
                    next[i]=Double.parseDouble(fields[i].getText().toString().trim());
                    if(!Double.isFinite(next[i])||next[i]<0||next[i]>maximum[i])throw new NumberFormatException();
                    if(i>0&&next[i]!=0)enabled=true;
                }
                if(next[1]!=Math.floor(next[1])||(next[4]==0)!=(next[5]==0)||next[4]>next[5]||
                    next[0]>0&&next[5]>next[0]||goals==0&&enabled)throw new NumberFormatException();
                org.json.JSONArray a=new org.json.JSONArray().put(snapshot[0]);
                for(double n:next)a.put(n);
                dialog.dismiss();editCommand("map_rules_checked",a.toString());
            }catch(org.json.JSONException|NumberFormatException e){note.setText(tr("Invalid rules (objectives required, check bounds and medal times)"));}
        });
    }
}
