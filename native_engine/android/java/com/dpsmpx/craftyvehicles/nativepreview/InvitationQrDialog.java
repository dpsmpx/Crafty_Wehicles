package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import com.dpsmpx.craftyvehicles.net.LanInvitation;
import java.util.function.*;

// Secure QR rendering only. Proof and generation validation are performed
// before display by the Activity; no key is stored separately.
final class InvitationQrDialog {
    private final Activity host;
    private final Function<String,String> translate;
    private final BiConsumer<LinearLayout,String> note;
    InvitationQrDialog(Activity host,Function<String,String> translate,BiConsumer<LinearLayout,String> note){this.host=host;this.translate=translate;this.note=note;}
    private String tr(String s){return translate.apply(s);}
    private void menuNote(LinearLayout body,String key){note.accept(body,key);}
    private AlertDialog invitationQrDialog;
    void closeInvitationQr(){
        if(invitationQrDialog!=null){AlertDialog old=invitationQrDialog;invitationQrDialog=null;old.dismiss();}
    }
    void displayInvitationQr(LanInvitation invite){
        closeInvitationQr();
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);
        menuNote(form,invite.endpoint());
        menuNote(form,"Scan with another device, copy the text, then review the invitation in Crafty Vehicles.");
        if(invite.protectedRoom())menuNote(form,"Invitation includes the private room key. Share only with intended players.");
        form.addView(new com.dpsmpx.craftyvehicles.ui.InvitationQrView(host,invite,tr("Invitation QR code")));
        ScrollView scroll=new ScrollView(host);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Invitation QR code")).setView(scroll).setPositiveButton(tr("Close"),null).create();
        if(dialog.getWindow()!=null)dialog.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        invitationQrDialog=dialog;
        dialog.setOnDismissListener(d->{if(invitationQrDialog==dialog)invitationQrDialog=null;});
        dialog.show();
    }
}
