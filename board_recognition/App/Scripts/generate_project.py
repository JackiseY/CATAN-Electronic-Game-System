#!/usr/bin/env python3
"""Generate a self-contained Xcode project without XcodeGen or CocoaPods."""
import hashlib
import json
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
# Preserve signing choices made interactively in Xcode when regenerating.
previous_settings = {}
project_file = ROOT/'BoardRecognition.xcodeproj/project.pbxproj'
if project_file.exists():
    previous = json.loads(subprocess.check_output(['plutil', '-convert', 'json', '-o', '-', str(project_file)], text=True))
    old_objects = previous.get('objects', {})
    app_target = next((v for v in old_objects.values() if v.get('isa') == 'PBXNativeTarget' and v.get('name') == 'BoardRecognition'), {})
    app_configs = old_objects.get(app_target.get('buildConfigurationList'), {}).get('buildConfigurations', [])
    for config_id in app_configs:
        entry = old_objects[config_id]
        settings = entry.get('buildSettings', {})
        if entry.get('isa') == 'XCBuildConfiguration' and 'PRODUCT_BUNDLE_IDENTIFIER' in settings:
            previous_settings[entry['name']] = {key: value for key, value in settings.items() if key in {
                'DEVELOPMENT_TEAM', 'PRODUCT_BUNDLE_IDENTIFIER', 'CODE_SIGN_STYLE',
                'CODE_SIGN_IDENTITY', 'PROVISIONING_PROFILE_SPECIFIER', 'PROVISIONING_PROFILE'
            }}
has_simulator = (ROOT/'Vendor/opencv2.xcframework/Info.plist').exists()
objects = {}
def uid(name):
    return hashlib.sha1(name.encode()).hexdigest()[:24].upper()
def obj(label, **fields):
    key = uid(label)
    objects[key] = fields
    return key
def file(path, kind):
    return obj(path, isa='PBXFileReference', lastKnownFileType=kind, path=path, sourceTree='<group>')
def build(ref):
    return obj('build:'+ref, isa='PBXBuildFile', fileRef=ref)

sources = [file(str(p.relative_to(ROOT)), {'.swift':'sourcecode.swift', '.mm':'sourcecode.cpp.objcpp', '.cpp':'sourcecode.cpp.cpp'}[p.suffix])
           for p in sorted((ROOT/'Sources').rglob('*')) if p.suffix in ('.swift','.cpp','.mm')]
headers = [file(str(p.relative_to(ROOT)), 'sourcecode.c.h') for p in sorted((ROOT/'Sources').rglob('*')) if p.suffix in ('.h','.hpp')]
resources = file('Resources', 'folder')
assets = file('Assets.xcassets', 'folder.assetcatalog')
# A top-level Resources folder makes CFBundle infer a legacy bundle layout.
# Keep developer assets in Resources, but package its children under AppResources.
# Explicit public resources: never bundle local keys, .env files, or editor backups.
resource_files = [file(str(p.relative_to(ROOT)), 'folder' if p.is_dir() else 'file')
                  for p in [ROOT/'Resources'/name for name in [
                      'reference_board.jpeg', 'sample_board.jpeg', 'terrain_profiles.json',
                      'Tinos-LICENSE.txt', 'OpenCV-LICENSE.txt',
                      'GeminiConfig.example.json']]]

# Copy only manifest-listed glyphs, never the entire developer template folder.
template_root = ROOT/'Resources/Templates'
manifest = json.loads((template_root/'manifest.json').read_text())
template_names = {'manifest.json'}
for entry in manifest:
    name = entry['file']
    if Path(name).name != name or not name.endswith('.png'):
        raise ValueError('Invalid template filename in the public resource manifest')
    template_names.add(name)
for name in template_names:
    path = template_root/name
    if path.is_symlink() or not path.is_file():
        raise ValueError('Missing or symlinked public template: ' + name)
template_files = [file('Resources/Templates/' + name, 'file') for name in sorted(template_names)]

framework = file('Vendor/opencv2.xcframework', 'wrapper.xcframework') if has_simulator else file('Vendor/opencv2.framework', 'wrapper.framework')
product = obj('product', isa='PBXFileReference', explicitFileType='wrapper.application', path='BoardRecognition.app', sourceTree='BUILT_PRODUCTS_DIR')
products = obj('products', isa='PBXGroup', children=[product], name='Products', sourceTree='<group>')
group = obj('root', isa='PBXGroup', children=sources+headers+[resources,assets,framework,products], sourceTree='<group>')
phases = [obj('assetResources',isa='PBXResourcesBuildPhase',buildActionMask=2147483647,files=[build(assets)],runOnlyForDeploymentPostprocessing=0),
          obj('sources',isa='PBXSourcesBuildPhase',buildActionMask=2147483647,files=[build(x) for x in sources],runOnlyForDeploymentPostprocessing=0),
          obj('resources',isa='PBXCopyFilesBuildPhase',name='Copy CV resources',dstPath='AppResources',dstSubfolderSpec=7,buildActionMask=2147483647,files=[build(ref) for ref in resource_files],runOnlyForDeploymentPostprocessing=0),
          obj('templateResources',isa='PBXCopyFilesBuildPhase',name='Copy number templates',dstPath='AppResources/Templates',dstSubfolderSpec=7,buildActionMask=2147483647,files=[build(ref) for ref in template_files],runOnlyForDeploymentPostprocessing=0),
          obj('frameworks',isa='PBXFrameworksBuildPhase',buildActionMask=2147483647,files=[build(framework)],runOnlyForDeploymentPostprocessing=0)]
common = dict(IPHONEOS_DEPLOYMENT_TARGET='17.0', SDKROOT='iphoneos', CLANG_CXX_LANGUAGE_STANDARD='c++17', CLANG_ENABLE_OBJC_ARC='YES',
              CLANG_ENABLE_MODULES='YES', SWIFT_VERSION='5.0', SWIFT_OBJC_BRIDGING_HEADER='Sources/Native/CVBridge.h',
              FRAMEWORK_SEARCH_PATHS=['$(inherited)'] if has_simulator else ['$(inherited)','$(PROJECT_DIR)/Vendor'],
              PRODUCT_BUNDLE_IDENTIFIER='edu.purdue.team27.BoardRecognition', PRODUCT_NAME='$(TARGET_NAME)', TARGETED_DEVICE_FAMILY='1',
              GENERATE_INFOPLIST_FILE='YES', INFOPLIST_KEY_NSBluetoothAlwaysUsageDescription='Catan uses Bluetooth to send your confirmed board JSON to the CATAN controller and save it on its SD card.', INFOPLIST_KEY_UILaunchScreen_Generation='YES',
              INFOPLIST_KEY_UIApplicationSceneManifest_Generation='YES', INFOPLIST_KEY_UISupportedInterfaceOrientations='UIInterfaceOrientationPortrait',
              INFOPLIST_KEY_CFBundleDisplayName='Catan', ASSETCATALOG_COMPILER_APPICON_NAME='AppIcon', MARKETING_VERSION='0.1.0',CURRENT_PROJECT_VERSION='1',
              SUPPORTED_PLATFORMS='iphoneos iphonesimulator', SUPPORTS_MACCATALYST='NO', SUPPORTS_MAC_DESIGNED_FOR_IPHONE_IPAD='NO',
              CODE_SIGN_STYLE='Automatic', ENABLE_USER_SCRIPT_SANDBOXING='YES',
              OTHER_LDFLAGS=['$(inherited)','-lc++','-lz','-framework','Accelerate','-framework','AVFoundation','-framework','CoreMedia','-framework','CoreVideo','-framework','CoreGraphics','-framework','QuartzCore','-framework','ImageIO','-framework','UIKit','-framework','Foundation'])
if has_simulator:
    common['ARCHS[sdk=iphonesimulator*]']='arm64'
else:
    common['EXCLUDED_ARCHS[sdk=iphonesimulator*]']='arm64'
configs=[]
for name in ['Debug','Release']:
    settings=common.copy(); settings.update(SWIFT_OPTIMIZATION_LEVEL='-Onone' if name=='Debug' else '-O', GCC_OPTIMIZATION_LEVEL='0' if name=='Debug' else 's', DEBUG_INFORMATION_FORMAT='dwarf')
    settings['ENABLE_TESTABILITY'] = 'YES' if name == 'Debug' else 'NO'
    settings['SWIFT_ACTIVE_COMPILATION_CONDITIONS'] = '$(inherited) DEBUG' if name == 'Debug' else '$(inherited)'
    settings.update(previous_settings.get(name, {}))
    configs.append(obj('target:'+name,isa='XCBuildConfiguration',buildSettings=settings,name=name))
configList=obj('targetConfigs',isa='XCConfigurationList',buildConfigurations=configs,defaultConfigurationIsVisible=0,defaultConfigurationName='Debug')
target=obj('target',isa='PBXNativeTarget',buildConfigurationList=configList,buildPhases=phases,buildRules=[],dependencies=[],name='BoardRecognition',productName='BoardRecognition',productReference=product,productType='com.apple.product-type.application')
projectConfigs=[obj('project:'+name,isa='XCBuildConfiguration',buildSettings={},name=name) for name in ['Debug','Release']]
projectConfigList=obj('projectConfigs',isa='XCConfigurationList',buildConfigurations=projectConfigs,defaultConfigurationIsVisible=0,defaultConfigurationName='Debug')
project=obj('project',isa='PBXProject',attributes={'LastUpgradeCheck':'2700'},buildConfigurationList=projectConfigList,compatibilityVersion='Xcode 14.0',developmentRegion='en',hasScannedForEncodings=0,knownRegions=['en','Base'],mainGroup=group,productRefGroup=products,projectDirPath='',projectRoot='',targets=[target])
# Hosted XCTest exercises the Swift/Objective-C error boundary on a real runtime.
test_sources = [file(str(p.relative_to(ROOT)), 'sourcecode.swift') for p in sorted((ROOT/'Tests/iOS').glob('*.swift'))]
fixtures = file('Tests/iOS/Fixtures', 'folder')
test_product = obj('testProduct', isa='PBXFileReference', explicitFileType='wrapper.cfbundle', path='BoardRecognitionTests.xctest', sourceTree='BUILT_PRODUCTS_DIR')
objects[products]['children'].append(test_product)
objects[group]['children'] += test_sources + [fixtures]
test_phases = [obj('testSources', isa='PBXSourcesBuildPhase', buildActionMask=2147483647, files=[build(x) for x in test_sources], runOnlyForDeploymentPostprocessing=0),
               obj('testResources', isa='PBXResourcesBuildPhase', buildActionMask=2147483647, files=[build(fixtures)], runOnlyForDeploymentPostprocessing=0),
               obj('testFrameworks', isa='PBXFrameworksBuildPhase', buildActionMask=2147483647, files=[], runOnlyForDeploymentPostprocessing=0)]
test_configs = []
for name in ['Debug', 'Release']:
    settings = dict(IPHONEOS_DEPLOYMENT_TARGET='17.0', SDKROOT='iphoneos', SWIFT_VERSION='5.0', PRODUCT_NAME='$(TARGET_NAME)',
                    PRODUCT_BUNDLE_IDENTIFIER='edu.purdue.team27.BoardRecognitionTests', GENERATE_INFOPLIST_FILE='YES', INFOPLIST_KEY_NSBluetoothAlwaysUsageDescription='Catan uses Bluetooth to send your confirmed board JSON to the CATAN controller and save it on its SD card.',
                    TEST_HOST='$(BUILT_PRODUCTS_DIR)/BoardRecognition.app/BoardRecognition', BUNDLE_LOADER='$(TEST_HOST)',
                    CODE_SIGN_STYLE='Automatic', TARGETED_DEVICE_FAMILY='1', SUPPORTED_PLATFORMS='iphoneos iphonesimulator',
                    SWIFT_OPTIMIZATION_LEVEL='-Onone', CLANG_ENABLE_MODULES='YES',
                    LD_RUNPATH_SEARCH_PATHS=['$(inherited)', '@executable_path/Frameworks', '@loader_path/Frameworks'])
    settings['ARCHS[sdk=iphonesimulator*]'] = 'arm64'
    test_configs.append(obj('test:'+name, isa='XCBuildConfiguration', buildSettings=settings, name=name))
test_config_list = obj('testConfigs', isa='XCConfigurationList', buildConfigurations=test_configs, defaultConfigurationIsVisible=0, defaultConfigurationName='Debug')
proxy = obj('testProxy', isa='PBXContainerItemProxy', containerPortal=project, proxyType=1, remoteGlobalIDString=target, remoteInfo='BoardRecognition')
dependency = obj('testDependency', isa='PBXTargetDependency', target=target, targetProxy=proxy)
test_target = obj('testTarget', isa='PBXNativeTarget', buildConfigurationList=test_config_list, buildPhases=test_phases, buildRules=[], dependencies=[dependency], name='BoardRecognitionTests', productName='BoardRecognitionTests', productReference=test_product, productType='com.apple.product-type.bundle.unit-test')
objects[project]['targets'].append(test_target)
# UI tests exercise actual navigation, help, and native recognition without live API calls.
ui_sources=[file(str(p.relative_to(ROOT)), 'sourcecode.swift') for p in sorted((ROOT/'Tests/UI').glob('*.swift'))]
ui_product=obj('uiProduct',isa='PBXFileReference',explicitFileType='wrapper.cfbundle',path='CatanUITests.xctest',sourceTree='BUILT_PRODUCTS_DIR')
objects[products]['children'].append(ui_product); objects[group]['children'] += ui_sources
ui_phases=[obj('uiSources',isa='PBXSourcesBuildPhase',buildActionMask=2147483647,files=[build(x) for x in ui_sources],runOnlyForDeploymentPostprocessing=0),obj('uiFrameworks',isa='PBXFrameworksBuildPhase',buildActionMask=2147483647,files=[],runOnlyForDeploymentPostprocessing=0)]
ui_configs=[]
for name in ['Debug','Release']:
    settings=dict(IPHONEOS_DEPLOYMENT_TARGET='17.0',SDKROOT='iphoneos',SWIFT_VERSION='5.0',PRODUCT_NAME='$(TARGET_NAME)',PRODUCT_BUNDLE_IDENTIFIER='edu.purdue.team27.CatanUITests',GENERATE_INFOPLIST_FILE='YES', INFOPLIST_KEY_NSBluetoothAlwaysUsageDescription='Catan uses Bluetooth to send your confirmed board JSON to the CATAN controller and save it on its SD card.',TEST_TARGET_NAME='BoardRecognition',CODE_SIGN_STYLE='Automatic',TARGETED_DEVICE_FAMILY='1',SUPPORTED_PLATFORMS='iphoneos iphonesimulator',SWIFT_OPTIMIZATION_LEVEL='-Onone',CLANG_ENABLE_MODULES='YES')
    settings['ARCHS[sdk=iphonesimulator*]']='arm64'
    ui_configs.append(obj('ui:'+name,isa='XCBuildConfiguration',buildSettings=settings,name=name))
ui_config_list=obj('uiConfigs',isa='XCConfigurationList',buildConfigurations=ui_configs,defaultConfigurationIsVisible=0,defaultConfigurationName='Debug')
ui_target=obj('uiTarget',isa='PBXNativeTarget',buildConfigurationList=ui_config_list,buildPhases=ui_phases,buildRules=[],dependencies=[dependency],name='CatanUITests',productName='CatanUITests',productReference=ui_product,productType='com.apple.product-type.bundle.ui-testing')
objects[project]['targets'].append(ui_target)
def serialize(value):
    if isinstance(value,dict): return '{\n'+''.join(json.dumps(str(k))+' = '+serialize(v)+';\n' for k,v in value.items())+'}'
    if isinstance(value,list): return '('+','.join(serialize(v) for v in value)+')'
    if isinstance(value,int): return str(value)
    return json.dumps(value)
folder=ROOT/'BoardRecognition.xcodeproj'; folder.mkdir(exist_ok=True)
(folder/'project.pbxproj').write_text('// !$*UTF8*$!\n'+serialize(dict(archiveVersion=1,classes={},objectVersion=56,objects=objects,rootObject=project)))
schemes=folder/'xcshareddata/xcschemes'; schemes.mkdir(parents=True,exist_ok=True)
ref=f'<BuildableReference BuildableIdentifier="primary" BlueprintIdentifier="{target}" BuildableName="BoardRecognition.app" BlueprintName="BoardRecognition" ReferencedContainer="container:BoardRecognition.xcodeproj"/>'
test_ref=f'<BuildableReference BuildableIdentifier="primary" BlueprintIdentifier="{test_target}" BuildableName="BoardRecognitionTests.xctest" BlueprintName="BoardRecognitionTests" ReferencedContainer="container:BoardRecognition.xcodeproj"/>'
ui_ref=f'<BuildableReference BuildableIdentifier="primary" BlueprintIdentifier="{ui_target}" BuildableName="CatanUITests.xctest" BlueprintName="CatanUITests" ReferencedContainer="container:BoardRecognition.xcodeproj"/>'
(schemes/'BoardRecognition.xcscheme').write_text(f'''<?xml version="1.0" encoding="UTF-8"?>
<Scheme LastUpgradeVersion="2700" version="1.3"><BuildAction parallelizeBuildables="YES" buildImplicitDependencies="YES"><BuildActionEntries><BuildActionEntry buildForTesting="YES" buildForRunning="YES" buildForProfiling="YES" buildForArchiving="YES" buildForAnalyzing="YES">{ref}</BuildActionEntry></BuildActionEntries></BuildAction><TestAction buildConfiguration="Debug" selectedDebuggerIdentifier="Xcode.DebuggerFoundation.Debugger.LLDB" selectedLauncherIdentifier="Xcode.IDEFoundation.Launcher.LLDB" shouldUseLaunchSchemeArgsEnv="YES"><Testables><TestableReference skipped="NO">{test_ref}</TestableReference><TestableReference skipped="NO">{ui_ref}</TestableReference></Testables></TestAction><LaunchAction buildConfiguration="Debug" selectedDebuggerIdentifier="Xcode.DebuggerFoundation.Debugger.LLDB" selectedLauncherIdentifier="Xcode.IDEFoundation.Launcher.LLDB" launchStyle="0" useCustomWorkingDirectory="NO" ignoresPersistentStateOnLaunch="NO" debugDocumentVersioning="YES" allowLocationSimulation="YES"><BuildableProductRunnable runnableDebuggingMode="0">{ref}</BuildableProductRunnable></LaunchAction><ProfileAction buildConfiguration="Release" shouldUseLaunchSchemeArgsEnv="YES" savedToolIdentifier="" useCustomWorkingDirectory="NO" debugDocumentVersioning="YES"><BuildableProductRunnable runnableDebuggingMode="0">{ref}</BuildableProductRunnable></ProfileAction><AnalyzeAction buildConfiguration="Debug"/><ArchiveAction buildConfiguration="Release" revealArchiveInOrganizer="YES"/></Scheme>''')
print(folder)
