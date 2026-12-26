package local.mx808.inspector.v17;
final class NativeBridge {
    static { System.loadLibrary("dt30bridge"); }
    static native String run(int mode,int usbFd,String pass,String stl,String bluetooth,String backup,String helper,String control,String date,String mirror);
}
