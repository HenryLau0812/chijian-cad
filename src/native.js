import { Capacitor, registerPlugin } from '@capacitor/core';
import { BleClient } from '@capacitor-community/bluetooth-le';
import { Filesystem, Directory, Encoding } from '@capacitor/filesystem';
import { Share } from '@capacitor/share';
if (Capacitor.isNativePlatform()) {
  window.NativeCAD = {
    ble: BleClient,
    lidar: Capacitor.getPlatform() === "ios" ? registerPlugin("CADRoomPlan") : null,
    async loadProjects() {
      try {const result=await Filesystem.readFile({path:'projects-v1.json',directory:Directory.Data,encoding:Encoding.UTF8});return result.data;}catch(error){const m=String(error?.message||error);if(/does not exist|not found|no such file/i.test(m))return null;throw error;}
    },
    async saveProjects(json) {
      await Filesystem.writeFile({path:'projects-v1.json',directory:Directory.Data,encoding:Encoding.UTF8,data:json});
    },
    async shareFile(name, blob) {
      const data = await new Promise((resolve,reject)=>{const reader=new FileReader();reader.onload=()=>resolve(String(reader.result).split(',')[1]);reader.onerror=reject;reader.readAsDataURL(blob)});
      const safeName = name.replace(/[\\/:*?"<>|]/g,'_');
      const {uri}= await Filesystem.writeFile({path:safeName,data,directory:Directory.Cache});
      await Share.share({title:safeName,files:[uri],dialogTitle:'保存或分享图纸'});
    }
  };
  window.dispatchEvent(new Event('nativecadready'));
}
