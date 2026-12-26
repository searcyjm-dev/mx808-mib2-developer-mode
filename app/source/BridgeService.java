package local.mx808.inspector.v17;
import android.app.Service;
import android.content.Intent;
import android.hardware.usb.*;
import android.os.*;
import java.io.File;

public final class BridgeService extends Service {
    private boolean running;
    private String execute(int mode,Bundle args) throws Exception {
        if(Build.VERSION.SDK_INT!=19||!"armeabi-v7a".equals(Build.CPU_ABI))throw new Exception("This experimental bridge supports the verified ARM32 Android 4.4 MX808 only.");
        String pass=args.getString("pass"),stl=args.getString("stl"),bt=args.getString("bt");
        DriverFiles.verify(pass,stl,bt);
        File nativeDir=new File(getApplicationInfo().nativeLibraryDir);
        String helper=new File(nativeDir,"libdt30worker.so").getAbsolutePath();
        String control=new File(nativeDir,"libdt30control.so").getAbsolutePath();
        if(!new File(helper).canExecute()||!new File(control).canRead())throw new Exception("Packaged helper or control library is unavailable.");
        String check=NativeBridge.run(0,-1,pass,stl,bt,null,helper,control,null,null);
        if(mode==0||!check.startsWith("BRIDGE_READY\n"))return check;
        UsbDeviceConnection conn=null;UsbInterface intf=null;boolean claimed=false,detached=false;
        String result;
        try{
            UsbManager mgr=(UsbManager)getSystemService(USB_SERVICE);
            UsbDevice dev=mgr.getDeviceList().get(args.getString("device"));
            if(dev==null||dev.getVendorId()!=0xa5a5||dev.getProductId()!=0x2539||!mgr.hasPermission(dev))throw new Exception("DT30 USB permission or device is unavailable.");
            if(dev.getInterfaceCount()!=1)throw new Exception("Unexpected USB interface count.");
            intf=dev.getInterface(0);boolean in=false,out=false;
            if(intf.getId()!=0||intf.getInterfaceClass()!=0||intf.getInterfaceSubclass()!=6||intf.getInterfaceProtocol()!=80||intf.getEndpointCount()!=2)throw new Exception("USB interface differs from the verified DT30 sample.");
            for(int i=0;i<intf.getEndpointCount();i++){
                UsbEndpoint ep=intf.getEndpoint(i);
                if(ep.getType()!=UsbConstants.USB_ENDPOINT_XFER_BULK||ep.getMaxPacketSize()!=64)throw new Exception("Unexpected USB transfer format.");
                in|=ep.getAddress()==0x81;out|=ep.getAddress()==0x02;
            }
            if(!in||!out)throw new Exception("Verified DT30 endpoints were not found.");
            String backup=null,mirror=null,date=args.getString("date");
            if(mode>=3){
                if(date==null||!date.matches("20[0-9]{2}-[0-9]{2}-[0-9]{2}"))throw new Exception("Select a diagnostic date from 2000 through 2099.");
                java.text.SimpleDateFormat format=new java.text.SimpleDateFormat("yyyy-MM-dd",java.util.Locale.US);format.setLenient(false);
                if(!date.equals(format.format(format.parse(date))))throw new Exception("The selected diagnostic date is invalid.");
                File dir=new File(getFilesDir(),"backups");
                if(!dir.isDirectory()&&!dir.mkdirs())throw new Exception("Private backup directory could not be created.");
                String name="5f-before-"+System.currentTimeMillis()+".json";
                backup=new File(dir,name).getAbsolutePath();
                mirror=new File(BackupFiles.liveDirectory(this),name).getAbsolutePath();
            }
            conn=mgr.openDevice(dev);if(conn==null)throw new Exception("Android could not open the authorized USB device.");
            claimed=conn.claimInterface(intf,false);
            if(!claimed){claimed=conn.claimInterface(intf,true);detached=claimed;}
            if(!claimed)throw new Exception("Android could not claim the interface. No app requests sent.");
            result=NativeBridge.run(mode,conn.getFileDescriptor(),pass,stl,bt,backup,helper,control,date,mirror);
        }finally{
            if(conn!=null){if(claimed)conn.releaseInterface(intf);conn.close();}
        }
        result+="\nAndroid USB connection released.";
        if(detached)result+="\nThe native driver was temporarily detached. Unplug and reconnect the OBD cable before returning to Autel Diagnostics.";
        return result;
    }
    private final Messenger endpoint=new Messenger(new Handler(){
        @Override public void handleMessage(Message msg){
            if(running||msg.what!=1||msg.replyTo==null)return;
            final int mode=msg.arg1;if(mode<0||mode>4)return;
            running=true;final Messenger reply=msg.replyTo;final Bundle args=msg.getData();
            try{reply.send(Message.obtain(null,10,android.os.Process.myPid(),0));}catch(RemoteException e){stopSelf();return;}
            new Thread(new Runnable(){public void run(){
                String text;
                try{text=execute(mode,args);}
                catch(Exception e){text="STOPPED\nAction stopped: "+e.getMessage()+"\nReconnect the OBD cable if the interface was claimed. If a write was underway, read its state before another attempt.";}
                catch(LinkageError e){text="STOPPED\nNative loader stopped: "+e.getMessage();}
                if(mode>=3){try{text+="\nBackup export manifest: "+BackupFiles.exportAll(BridgeService.this).getAbsolutePath();}catch(Exception e){text+="\nAdditional backup export stopped: "+e.getMessage()+". Private and pre-write Download copies are retained.";}}
                try {
                    File dir=getExternalFilesDir(null);
                    if(dir==null)dir=getFilesDir();
                    File report=new File(dir,"mx808-v171-mode"+mode+"-"+System.currentTimeMillis()+".txt");
                    java.io.FileOutputStream stream=new java.io.FileOutputStream(report);
                    try{stream.write(text.getBytes("UTF-8"));stream.getFD().sync();}finally{stream.close();}
                    text+="\nReport saved: "+report.getName();
                }catch(Exception e){text+="\nReport could not be saved: "+e.getMessage();}
                Message result=Message.obtain(null,11);Bundle data=new Bundle();data.putString("result",text);result.setData(data);
                try{reply.send(result);}catch(RemoteException ignored){}
                stopSelf();
            }},"Explicit DT30 / 5F action").start();
        }
    });
    @Override public IBinder onBind(Intent intent){return endpoint.getBinder();}
    @Override public void onDestroy(){super.onDestroy();android.os.Process.killProcess(android.os.Process.myPid());}
}
