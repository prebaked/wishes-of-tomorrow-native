import plistlib,shutil,pathlib
P=pathlib.Path
app=P('Wishes.app')
app.mkdir(exist_ok=True)
import os
bundle=os.environ['PRODUCT_BUNDLE_IDENTIFIER']
team=os.environ['DEVELOPMENT_TEAM']
(app/'Info.plist').write_bytes(plistlib.dumps(dict(CFBundleIdentifier=bundle,CFBundleName='Wishes',CFBundleDisplayName='Wishes',CFBundleExecutable='Wishes',CFBundlePackageType='APPL',CFBundleVersion='24',CADisableMinimumFrameDurationOnPhone=True,CFBundleShortVersionString='1.3.1',CFBundleSupportedPlatforms=['iPhoneOS'],LSRequiresIPhoneOS=True,MinimumOSVersion='16.0',UIDeviceFamily=[1,2],UILaunchScreen={},UIRequiresFullScreen=True,UIStatusBarHidden=True,UIViewControllerBasedStatusBarAppearance=False,UIFileSharingEnabled=True,LSSupportsOpeningDocumentsInPlace=True,UISupportedInterfaceOrientations=['UIInterfaceOrientationLandscapeLeft','UIInterfaceOrientationLandscapeRight','UIInterfaceOrientationPortrait'])))
P('sign.plist').write_bytes(plistlib.dumps({'application-identifier':team+'.'+bundle,'com.apple.developer.team-identifier':team,'get-task-allow':True}))
shutil.copyfile(P('Wishes.mobileprovision'),app/'embedded.mobileprovision')
# Refresh regenerated scenes even when packaging over a previous build.
shutil.copytree('game/build/native64/DramaticShape',app/'DramaticShape',dirs_exist_ok=True)
p=app/'Info.plist'
info=plistlib.loads(p.read_bytes())
info['UIApplicationSceneManifest']={'UIApplicationSupportsMultipleScenes':False,'UISceneConfigurations':{'UIWindowSceneSessionRoleApplication':[{'UISceneConfigurationName':'Wishes','UISceneDelegateClassName':'WishesScene'}]}}
p.write_bytes(plistlib.dumps(info))

# Compile one opaque master. actool creates the device renditions and icon keys.
import subprocess, tempfile
with tempfile.TemporaryDirectory() as work:
    output = P(work)
    partial = output / 'icons.plist'
    subprocess.run(['xcrun', 'actool', str(P('Icons.xcassets').resolve()), '--compile', work,
                    '--app-icon', 'AppIcon', '--platform', 'iphoneos',
                    '--minimum-deployment-target', info['MinimumOSVersion'],
                    '--target-device', 'iphone', '--target-device', 'ipad',
                    '--output-partial-info-plist', str(partial)], check=True)
    icons = plistlib.loads(partial.read_bytes())
    assert all(k in icons for k in ('CFBundleIcons', 'CFBundleIcons~ipad'))
    for asset in [output/'Assets.car', *output.glob('AppIcon*.png')]:
        shutil.copyfile(asset, app/asset.name)
    info.update(icons)
info['LSApplicationCategoryType'] = 'public.app-category.role-playing-games'
info['GCSupportsGameMode'] = True
info['LSSupportsGameMode'] = True
info['UIBackgroundModes'] = ['fetch']
p.write_bytes(plistlib.dumps(info))
