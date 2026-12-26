package local.mx808.inspector.v17;
import android.app.*;
import android.content.*;
import android.content.pm.ApplicationInfo;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.hardware.usb.*;
import android.os.*;
import android.view.*;
import android.widget.*;
import java.io.File;
import java.util.Map;

public final class Inspector extends Activity {
    private static final int BG=0xff0c1826,PANEL=0xff162a3d,WHITE=0xfff5f9ff,MINT=0xff66e4c8,MUTED=0xffb7cbdd,AMBER=0xffffca78;
    private static final String USB_RESULT="local.mx808.inspector.v17.USB_RESULT";
    private LinearLayout body;
    private ScrollView scroll;
    private boolean busy,bound,readyOff,readyOn,readyLimited;
    private int workerPid,pendingMode;
    private String[] pendingPaths;
    private String selectedDate,pendingDate;
    private String pendingDevice,report="Ready. Start with Check library bridge. No action starts automatically.";
    private final Handler timer=new Handler();
    private final Runnable deadline=new Runnable(){public void run(){
        readyOff=readyOn=readyLimited=false;
        report="The action timed out and its private worker was stopped. Reconnect the OBD cable. If enabling was underway, its result is unknown; use Read 5F before another write.";
        finishWorker(true);render();
    }};
    private final Messenger replies=new Messenger(new Handler(){
        @Override public void handleMessage(Message msg){
            if(!busy)return;
            if(msg.what==10){workerPid=msg.arg1;return;}
            if(msg.what!=11)return;
            String raw=msg.getData().getString("result");if(raw==null)raw="STOPPED\nNo result returned.";
            int split=raw.indexOf('\n');String status=split<0?raw:raw.substring(0,split);
            report=split<0?raw:raw.substring(split+1);
            readyOff=status.equals("5F_READY_OFF");readyLimited=status.equals("5F_READY_OFF_LIMITED");readyOn=status.equals("5F_READY_ON")||status.equals("ENABLE_OK");
            finishWorker(false);render();
            scroll.post(new Runnable(){public void run(){scroll.fullScroll(View.FOCUS_DOWN);}});
        }
    });
    private final ServiceConnection connection=new ServiceConnection(){
        public void onServiceConnected(ComponentName name,IBinder binder){
            if(!busy)return;
            Message job=Message.obtain(null,1,pendingMode,0);job.replyTo=replies;
            Bundle args=new Bundle();args.putString("pass",pendingPaths[0]);args.putString("stl",pendingPaths[1]);args.putString("bt",pendingPaths[2]);args.putString("device",pendingDevice);args.putString("date",pendingDate);job.setData(args);
            try{new Messenger(binder).send(job);}catch(RemoteException e){report="Private worker connection failed.";finishWorker(true);render();}
        }
        public void onServiceDisconnected(ComponentName name){if(busy){readyOff=readyOn=readyLimited=false;report="The native worker exited unexpectedly. Reconnect the OBD cable and read 5F again before enabling.";finishWorker(false);render();}}
    };
    private final BroadcastReceiver updates=new BroadcastReceiver(){
        @Override public void onReceive(Context context,Intent intent){
            if(UsbManager.ACTION_USB_DEVICE_DETACHED.equals(intent.getAction()))readyOff=readyOn=readyLimited=false;
            render();
        }
    };
    private void finishWorker(boolean terminate){
        timer.removeCallbacks(deadline);
        if(terminate&&workerPid>0)android.os.Process.killProcess(workerPid);
        if(bound){bound=false;unbindService(connection);}
        workerPid=0;busy=false;
    }
    private int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private GradientDrawable fill(int color){GradientDrawable d=new GradientDrawable();d.setColor(color);d.setCornerRadius(dp(9));return d;}
    private TextView text(LinearLayout parent,String value,int size,int color,boolean bold){
        TextView t=new TextView(this);t.setText(value);t.setTextSize(size);t.setTextColor(color);t.setPadding(0,dp(4),0,dp(4));t.setLineSpacing(dp(1),1);
        if(bold)t.setTypeface(Typeface.DEFAULT_BOLD);parent.addView(t);return t;
    }
    private LinearLayout card(String title){
        LinearLayout box=new LinearLayout(this);box.setOrientation(LinearLayout.VERTICAL);box.setPadding(dp(16),dp(9),dp(16),dp(12));box.setBackground(fill(PANEL));
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,-2);p.setMargins(0,dp(5),0,dp(5));body.addView(box,p);text(box,title,14,MINT,true);return box;
    }
    private Button button(LinearLayout parent,String title,boolean enabled,View.OnClickListener action){
        Button b=new Button(this);b.setText(title);b.setTextSize(16);b.setTypeface(Typeface.DEFAULT_BOLD);b.setTextColor(BG);b.setBackground(fill(enabled?MINT:MUTED));b.setEnabled(enabled);
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,dp(48));p.setMargins(0,dp(5),0,dp(4));parent.addView(b,p);b.setOnClickListener(action);return b;
    }
    private String[] paths(){
        try{
            ApplicationInfo app=getPackageManager().getApplicationInfo("com.Autel.maxi",0);File dir=new File(app.nativeLibraryDir);
            File pass=new File(Environment.getExternalStorageDirectory(),"Scan/LibPassthru/libpassthru.so");
            if(!pass.isFile()||!pass.canRead())pass=new File(dir,"libpassthru.so");
            return new String[]{pass.getAbsolutePath(),new File(dir,"libstlport_shared.so").getAbsolutePath(),new File(dir,"libautel_bluetooth.so").getAbsolutePath()};
        }catch(Exception e){return null;}
    }
    private UsbDevice target(UsbManager mgr){
        UsbDevice found=null;for(UsbDevice dev:mgr.getDeviceList().values())if(dev.getVendorId()==0xa5a5&&dev.getProductId()==0x2539){if(found!=null)return null;found=dev;}return found;
    }
    private void start(final int mode,final String device){
        if(busy)return;
        final String[] files=paths();if(files==null){report="Existing Autel libraries were not located.";render();return;}
        if(mode==0){launch(mode,device,files);return;}
        String message=mode==1?
            "Close Autel Diagnostics. This tests the DT30 device-open and version APIs through USB. It opens no vehicle channel. Reconnect the OBD cable afterward.":mode==2?
            "Park the Jetta with the engine off and ignition on. Close Autel Diagnostics. This reads 5F identity, Developer Mode, and the existing tester/date records in a temporary development session. It writes no persistent vehicle setting. Reconnect the OBD cable afterward.":
            "Park the Jetta with the engine off and ignition on. Close Autel Diagnostics. The app rechecks 5C0035684B / 0368 and saves the current flag and available metadata in verified private and Download backups. It then writes F198 (six FF bytes), F199 (selected date "+selectedDate+"), and 243F=01, in that order, once each. It requires a positive reply at each step and reads back Developer Mode. Check the date before continuing. Reconnect the OBD cable afterward.";
        if(mode==4)message="The radio explicitly declined reading some prior tester/date values (NRC 31). Those unavailable values CANNOT be backed up or restored from this backup. The known Developer Mode flag and any readable records will be backed up; unknown records are saved as null with the refusal code.\n\nContinue only if you accept writing the fixed factory preparation records without all prior tester/date values.\n\n"+message;
        new AlertDialog.Builder(this).setTitle(mode==4?"Accept unavailable tester/date history":mode==3?"Enable 5F Developer Mode":mode==2?"Read 5F and menu state":"Read DT30 version")
            .setMessage(message+"\n\nRadio reads are verified on this Jetta. The added tester/date preparation has passed offline tests and still needs vehicle validation. Vendor initialization has not been fully audited.")
            .setNegativeButton("Cancel",null).setPositiveButton(mode==4?"Accept limitation and enable":mode==3?"Enable Developer Mode":"Start",new DialogInterface.OnClickListener(){public void onClick(DialogInterface d,int which){launch(mode,device,files);}}).show();
    }
    private void launch(int mode,String device,String[] files){
        pendingMode=mode;pendingDevice=device;pendingPaths=files;pendingDate=selectedDate;workerPid=0;busy=true;readyOff=readyOn=readyLimited=false;
        report=mode==0?"Testing the separate USB helper...":"Running the selected fixed action...";
        bound=bindService(new Intent(this,BridgeService.class),connection,BIND_AUTO_CREATE);
        if(bound)timer.postDelayed(deadline,90000);else{busy=false;report="Could not start the private worker.";}
        render();
    }
    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        selectedDate=state==null?null:state.getString("diagnosticDate");
        if(selectedDate==null)selectedDate=new java.text.SimpleDateFormat("yyyy-MM-dd",java.util.Locale.US).format(new java.util.Date());
        IntentFilter filter=new IntentFilter(USB_RESULT);filter.addAction(UsbManager.ACTION_USB_DEVICE_DETACHED);registerReceiver(updates,filter);
        scroll=new ScrollView(this);scroll.setBackgroundColor(BG);body=new LinearLayout(this);body.setOrientation(LinearLayout.VERTICAL);body.setPadding(dp(18),dp(10),dp(18),dp(18));scroll.addView(body);setContentView(scroll);render();
        if(getIntent().getBooleanExtra("offline_check",false))body.post(new Runnable(){public void run(){start(0,null);}});
    }
    @Override protected void onResume(){super.onResume();if(body!=null)render();}
    private void render(){
        if(body==null)return;int y=scroll.getScrollY();body.removeAllViews();
        text(body,"MX808 5F Developer Mode",23,WHITE,true);text(body,"2017 JETTA    /    FIXED ACTIONS    /    OFFLINE    /    v1.7.1",12,MINT,true);
        text(body,"Target: TechniSat / Preh 5C0035684B, H31, US 0368T. The separate helper uses Android USB permission. Enabling remains locked until a successful matched read.",15,MUTED,false);
        final UsbManager manager=(UsbManager)getSystemService(USB_SERVICE);
        final UsbDevice dev=manager==null?null:target(manager);final String name=dev==null?null:dev.getDeviceName();
        boolean permitted=dev!=null&&manager.hasPermission(dev);boolean available=paths()!=null;
        LinearLayout bridge=card("1. LIBRARY BRIDGE");
        text(bridge,"This check runs the separate helper and its I/O control test. Keep the vehicle disconnected for this check. It does not claim USB or call the DT30.",15,MUTED,false);
        button(bridge,busy?"Action running...":"Check library bridge",available&&!busy,new View.OnClickListener(){public void onClick(View v){start(0,null);}});
        LinearLayout usb=card("2. DT30 USB");
        text(usb,dev==null?"A5A5:2539 is not visible. Connect the DT30 / OBD cable to power it.":"A5A5:2539 detected. USB permission: "+(permitted?"granted":"not granted"),16,WHITE,true);
        if(dev!=null&&!permitted)button(usb,"Grant Android USB permission",!busy,new View.OnClickListener(){public void onClick(View v){
            Intent reply=new Intent(USB_RESULT).setPackage(getPackageName());PendingIntent pending=PendingIntent.getBroadcast(Inspector.this,0,reply,PendingIntent.FLAG_ONE_SHOT|PendingIntent.FLAG_CANCEL_CURRENT);
            manager.requestPermission(dev,pending);
        }});
        button(usb,"Read DT30 version",available&&permitted&&!busy,new View.OnClickListener(){public void onClick(View v){start(1,name);}});
        LinearLayout ecu=card("3. 5F IDENTITY AND DEVELOPER MODE");
        text(ecu,"Reads verify the matched unit and Developer Mode state, and try to read tester/date history. An explicit NRC 31 refusal is recorded as unavailable; other failures stop the workflow.",15,MUTED,false);
        button(ecu,"Read 5F and Developer Mode",available&&permitted&&!busy,new View.OnClickListener(){public void onClick(View v){start(2,name);}});
        text(ecu,"Diagnostic record date: "+selectedDate,16,WHITE,true);
        button(ecu,"Change diagnostic date",!busy,new View.OnClickListener(){public void onClick(View v){
            java.util.Calendar today=java.util.Calendar.getInstance();int year=today.get(java.util.Calendar.YEAR),month=today.get(java.util.Calendar.MONTH),day=today.get(java.util.Calendar.DAY_OF_MONTH);
            try{year=Integer.parseInt(selectedDate.substring(0,4));month=Integer.parseInt(selectedDate.substring(5,7))-1;day=Integer.parseInt(selectedDate.substring(8,10));}catch(Exception ignored){}
            year=Math.max(2000,Math.min(2099,year));
            DatePickerDialog picker=new DatePickerDialog(Inspector.this,new DatePickerDialog.OnDateSetListener(){public void onDateSet(DatePicker p,int y,int m,int d){selectedDate=String.format(java.util.Locale.US,"%04d-%02d-%02d",y,m+1,d);render();}},year,month,day);
            java.util.Calendar min=java.util.Calendar.getInstance();min.clear();min.set(2000,0,1);java.util.Calendar max=java.util.Calendar.getInstance();max.clear();max.set(2099,11,31);
            picker.getDatePicker().setMinDate(min.getTimeInMillis());picker.getDatePicker().setMaxDate(max.getTimeInMillis());picker.show();
        }});
        if(readyLimited)text(ecu,"Some prior tester/date values are unavailable. Their old values cannot be restored from the backup. Continuing requires a separate confirmation.",15,AMBER,true);
        button(ecu,readyOn?"Developer Mode is already enabled":readyLimited?"Enable with unavailable tester/date history":"Enable Developer Mode",available&&permitted&&(readyOff||readyLimited)&&!busy&&selectedDate.matches("20[0-9]{2}-[0-9]{2}-[0-9]{2}"),new View.OnClickListener(){public void onClick(View v){start(readyLimited?4:3,name);}});
        text(ecu,"Enable writes only the fixed F198 tester record, selected F199 date, and 243F=01. No coding, ECU resets, firmware updates, arbitrary commands, or security-key routines are included.",14,MINT,false);
        LinearLayout results=card("RESULTS");text(results,report,15,WHITE,false).setTextIsSelectable(true);
        text(results,"After finishing, reconnect the OBD cable before using Autel Diagnostics. Before a write retry, review the report and read the current state. Backups are verified privately and in Download / MX808-5F-Backups before the first write.",14,AMBER,false);
        text(results,"Results are saved automatically. Older custom apps are removed after their backups and the new version are verified.",14,MUTED,false);
        button(results,"Export saved backups",!busy,new View.OnClickListener(){public void onClick(View v){startActivity(new Intent(Inspector.this,BackupExportActivity.class));}});
        button(results,"Refresh USB status",!busy,new View.OnClickListener(){public void onClick(View v){render();}});
        final int restore=y;scroll.post(new Runnable(){public void run(){scroll.scrollTo(0,restore);}});
    }
    @Override protected void onDestroy(){finishWorker(true);unregisterReceiver(updates);super.onDestroy();}
    @Override protected void onSaveInstanceState(Bundle state){state.putString("diagnosticDate",selectedDate);super.onSaveInstanceState(state);}
}
