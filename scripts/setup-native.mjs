import { execFileSync } from 'node:child_process';
import { existsSync,readFileSync,writeFileSync } from 'node:fs';
const platform=process.argv[2];if(!['ios','android'].includes(platform))throw Error('Choose ios or android');
function cap(...args){execFileSync(process.execPath,['node_modules/@capacitor/cli/bin/capacitor',...args],{stdio:'inherit'})}
execFileSync(process.execPath,['scripts/build.mjs'],{stdio:'inherit'});
if(!existsSync(platform))cap('add',platform);
if(platform==='ios'){
 const path='ios/App/App/Info.plist';let s=readFileSync(path,'utf8');let values={NSBluetoothAlwaysUsageDescription:'连接您自己的蓝牙激光测距仪，接收测量数据。',NSBluetoothPeripheralUsageDescription:'连接蓝牙激光测距仪。',NSCameraUsageDescription:'拍摄现场照片并关联测量点。',NSPhotoLibraryUsageDescription:'选取现场照片并关联测量点。'};
 for(const [k,v] of Object.entries(values))if(!s.includes(`<key>${k}</key>`))s=s.replace('</dict>\n</plist>',`\t<key>${k}</key>\n\t<string>${v}</string>\n</dict>\n</plist>`);
 writeFileSync(path,s);
}
if(platform==='android'){
 const path='android/app/src/main/AndroidManifest.xml';let s=readFileSync(path,'utf8');let tags=[['android.permission.BLUETOOTH_SCAN',' android:usesPermissionFlags="neverForLocation"'],['android.permission.BLUETOOTH_CONNECT',''],['android.permission.BLUETOOTH',' android:maxSdkVersion="30"'],['android.permission.BLUETOOTH_ADMIN',' android:maxSdkVersion="30"'],['android.permission.ACCESS_FINE_LOCATION',' android:maxSdkVersion="30"']];
 for(const [name,extra] of tags)if(!s.includes(`android:name="${name}"`))s=s.replace('</manifest>',`    <uses-permission android:name="${name}"${extra} />\n</manifest>`);
 writeFileSync(path,s);
}
cap('sync',platform);console.log(`Native source prepared: npx cap open ${platform}`);
