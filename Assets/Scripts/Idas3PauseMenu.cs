using System;
using UnityEngine;
using Theme=Idas3MenuTheme;

// The host owns pause/input/network behavior. This view emits explicit commands
// and remains usable while an online race continues at its normal source rate.
public sealed partial class Idas3PauseMenu : MonoBehaviour
{
    public enum Command {None,Resume,Restart,ReturnToCourse,LeaveOnline,Quit,Retire,FullTune,Replays}
    private const float Width=1040,Height=680;
    private static readonly Color Edge=Theme.Division,Red=Theme.Red,Muted=Theme.Secondary;
    private GUIStyle leftAction,courseLabel;
    public enum Category {Audio,Graphics,Gameplay,Controls,Steering,Online,Replays,Hud,Updates}
    private static readonly string[] Tabs={"AUDIO","DISPLAY & GRAPHICS","GAMEPLAY","CONTROLS","STEERING & WHEEL","ONLINE","REPLAYS","HUD & MAP","UPDATES"};
    private static readonly int[] HudSizeGroups={1,2,3,6,7,4,9,8,10};
    private static readonly string[] HudSizeNames={"TIME / SECTION TIMES","SPEEDOMETER / GEAR","TIME ATTACK RECORDS","LEGEND OPPONENT PANEL","ONLINE OPPONENT PANEL","REAR-VIEW MIRROR","TIME EXTENDED","ACCEPTING CHALLENGERS","ORNAMENT / KEYCHAIN"};
    public string ReplayStatus {get;set;}="Finished recordings are saved on this computer.";
    public string CommunityStatus {get;set;}="Community times ready.";
    public Idas3Updates Updates {get;set;}
    private static readonly string[] DisplayModes={"WINDOWED","BORDERLESS","FULLSCREEN"};
    private static readonly string[] CameraModes={"BUMPER","CHASE"};
    private static readonly string[] ControllerResponses={"FLYCAST GAMEPAD","PREVIOUS RESPONSE","FLYCAST WHEEL"};
    private static readonly int[] FrameCaps={0,30,60,90,120,144,165,240,360},AaValues={0,2,4,8};
    private Idas3GameOptions options;
    private Idas3ControlBindings bindings;
    private Idas3ControllerDevices controllerDevices;
    private Idas3WheelFeedback wheelFeedback;
    private int bindingColumn, lastBindingSelection=-1;
    private Vector2 bindingScroll;
    private bool wheelNavigation,wheelEditing;
    private bool bindingChoice;
    private int bindingChoiceSelection;
    internal bool BindingChoiceVisible=>bindingChoice;
    internal bool WheelEditing=>wheelEditing;
    internal void SetWheelNavigation(bool enabled){if(wheelNavigation!=enabled)wheelEditing=false;wheelNavigation=enabled;}
    private Idas3ControlBindings.ActionId captureAction;
    private Idas3ControlBindings.Slot captureSlot;
    private GUIStyle title,heading,label,small,wrapped,button,bindingButton,attractPromptStyle;
    private bool online,canRetire,canRestart,showOptions,hudSizesOpen,previousCursorVisible;
    private bool attractPromptRequested;
    private string attractControlLabel="VIEW CHANGE";
    private CursorLockMode previousCursorLock;
    private string courseName="MOUNTAIN PASS",notice="";
    private int tab,selection,blockThroughFrame=-1,modalSelection;
    private Command queued,pending;
    private RenderTexture diagnosticTarget;
    private string frameRateText="";
    private double frameRateSampleStart;
    private int frameRateSampleCount;
    public event Action<bool> OpenChanged;
    public bool IsOpen {get;private set;}
    public bool AttractOptions {get;private set;}
    public bool AttractPromptVisible=>attractPromptRequested&&!IsOpen;
    public float AttractHoldProgress {get;private set;}
    public bool BlocksGameInput=>IsOpen||Time.frameCount<=blockThroughFrame;
    public float FrameRate {get;set;}
    public int SelectedTab=>tab;
    internal int DiagnosticSelection=>selection;
    public bool OptionsVisible=>showOptions;
    internal bool HudSizesVisible=>showOptions&&hudSizesOpen;
    private void OpenHudSizes(){hudSizesOpen=true;selection=1;wheelEditing=false;notice="";}
    internal Idas3HudEditor HudEditor { get; private set; }
    internal Idas3HudCustomization HudCustomization { get; private set; }
    internal bool CustomizingHud=>HudCustomization!=null&&HudCustomization.IsOpen;
    internal bool EditingLayout=>HudEditor!=null&&HudEditor.IsOpen;
    internal bool EditingHud=>CustomizingHud||EditingLayout;
    internal void OpenHudEditor(){if(EditingHud)return;if(HudEditor==null)HudEditor=gameObject.AddComponent<Idas3HudEditor>();HudEditor.Open(options,this);}
    internal void OpenHudEditor(Idas3GameOptions.Values initial,Action<bool,Idas3GameOptions.Values> onClosed,int initialGroup)
    {
        if(EditingLayout||!CustomizingHud)return;
        if(HudEditor==null)HudEditor=gameObject.AddComponent<Idas3HudEditor>();
        HudEditor.Open(options,this,initial,(saved,layout)=>{blockThroughFrame=Time.frameCount+1;onClosed?.Invoke(saved,layout);},initialGroup);
    }
    internal void OpenHudCustomization(){if(EditingHud)return;if(HudCustomization==null)HudCustomization=gameObject.AddComponent<Idas3HudCustomization>();HudCustomization.Open(options,this);}
    internal void HudCustomizationClosed(bool saved){blockThroughFrame=Time.frameCount+1;notice=saved?"HUD CUSTOMIZATION SAVED":"";}
    public bool FullTuneAvailable {get;set;}
    public bool DiagnosticCaptureReady {get;private set;}
    public int DiagnosticRepaints {get;private set;}
    public void Initialize(Idas3GameOptions owner){options=owner??throw new ArgumentNullException(nameof(owner));}
    public void InitializeBindings(Idas3ControlBindings owner){bindings=owner??throw new ArgumentNullException(nameof(owner));}
    public void InitializeWheelFeedback(Idas3WheelFeedback owner){wheelFeedback=owner??throw new ArgumentNullException(nameof(owner));}
    public void InitializeControllerDevices(Idas3ControllerDevices owner){
        if(controllerDevices!=null)controllerDevices.ActiveDeviceChanged-=ControllerDeviceChanged;
        controllerDevices=owner??throw new ArgumentNullException(nameof(owner));
        controllerDevices.ActiveDeviceChanged+=ControllerDeviceChanged;
    }
    private void ControllerDeviceChanged(){
        bindings?.CancelCapture();blockThroughFrame=Time.frameCount+1;
        notice="Controller changed. Draft bindings are kept. APPLY saves all profiles.";
    }
    public void SetContext(bool isOnline,bool restartAllowed,string track,bool retireAllowed=false){online=isOnline;canRetire=retireAllowed&&!isOnline;canRestart=restartAllowed;courseName=string.IsNullOrWhiteSpace(track)?"MOUNTAIN PASS":track;}
    public void SetAttractPrompt(bool visible,float progress,string controlLabel){
        attractPromptRequested=visible;
        AttractHoldProgress=visible&&!float.IsNaN(progress)&&!float.IsInfinity(progress)?Mathf.Clamp01(progress):0;
        string hint=string.IsNullOrWhiteSpace(controlLabel)?"VIEW CHANGE":controlLabel.Trim();
        attractControlLabel=hint.StartsWith("VIEW CHANGE",StringComparison.OrdinalIgnoreCase)?hint:"VIEW CHANGE ("+hint+")";
    }
    public void OpenAttractOptions(){
        if(IsOpen)return;
        SetOpen(true,true);
    }
    public void SetOpen(bool open)=>SetOpen(open,false);
    private void SetOpen(bool open,bool attractContext){
        blockThroughFrame=Time.frameCount+1;if(open==IsOpen)return;
        IsOpen=open;localRankingsOpen=false;bindingChoice=false;hudSizesOpen=false;
        if(open){
            AttractOptions=attractContext;
            previousCursorVisible=Cursor.visible;previousCursorLock=Cursor.lockState;
            Cursor.lockState=CursorLockMode.None;Cursor.visible=true;
            showOptions=attractContext;selection=0;wheelEditing=false;pending=Command.None;notice="";options?.BeginEdit();bindings?.BeginEdit();
            if(attractContext){tab=0;queued=Command.None;AttractHoldProgress=0;}
        }else{
            if(CustomizingHud)HudCustomization.Close(false);
            if(HudEditor!=null&&HudEditor.IsOpen)HudEditor.Close(false);
            // Returning to driving must preserve a held pedal or steering axis.
            // The host separately guards the closing menu button against reuse.
            options?.RevertDisplay();bindings?.CancelCapture();bindings?.CancelEdit(false);pending=Command.None;
            if(AttractOptions){options?.BeginEdit();showOptions=false;queued=Command.None;AttractHoldProgress=0;}
            Cursor.lockState=previousCursorLock;Cursor.visible=previousCursorVisible;
        }
        // Keep the context available to the host through the closing callback.
        OpenChanged?.Invoke(open);
        if(!open)AttractOptions=false;
    }
    public void SelectCategory(Category category)=>SelectTab((int)category);
    internal int OptionRows=>Rows;
    public void SelectTab(int index){
        if(!IsOpen)SetOpen(true);
        if(bindings!=null&&bindings.IsCapturing)return;
        if(!showOptions){options.BeginEdit();bindings?.BeginEdit();}showOptions=true;localRankingsOpen=false;tab=Wrap(index,Tabs.Length);selection=1;wheelEditing=false;hudSizesOpen=false;notice="";
        if(tab==3&&controllerDevices!=null)bindingColumn=controllerDevices.Controls.Count>0?3:0;
        if(tab==4)wheelFeedback?.RefreshDevices();
    }
    public void Navigate(int delta){
        if(localRankingsOpen){ChangeRankPage(delta);return;}
        if(EditingLayout){HudEditor.Navigate(delta);return;}
        if(CustomizingHud){HudCustomization.Navigate(delta);return;}
        if(EditingHud)return;
        if(!IsOpen||delta==0||BindingInputBlocked)return;
        if(bindingChoice){bindingChoiceSelection=Wrap(bindingChoiceSelection+Math.Sign(delta),3);return;}
        if(Modal){modalSelection=1-modalSelection;return;}
        wheelEditing=false;
        if(showOptions&&selection==0){ChangeCategory(delta);return;}
        selection=showOptions?1+Wrap(selection-1+Math.Sign(delta),Rows+3):Wrap(selection+Math.Sign(delta),online?4:5);
    }
    public void NavigateHorizontal(int delta){
        if(localRankingsOpen){ChangeRankPage(delta);return;}
        if(EditingLayout){HudEditor.NavigateHorizontal(delta,wheelNavigation);return;}
        if(CustomizingHud){if(wheelNavigation)HudCustomization.Navigate(delta);else HudCustomization.NavigateHorizontal(delta);return;}
        if(EditingHud)return;
        if(!IsOpen||delta==0||BindingInputBlocked)return;
        if(bindingChoice){bindingChoiceSelection=Wrap(bindingChoiceSelection+Math.Sign(delta),3);return;}
        if(Modal){modalSelection=1-modalSelection;return;}
        if(wheelNavigation&&!wheelEditing){Navigate(delta);return;}
        if(!showOptions)return;
        if(selection==0){ChangeCategory(delta);return;}
        if(selection<=Rows){if(tab==3){if(DeviceRowSelected)ChangeControllerDevice(Math.Sign(delta));else bindingColumn=Wrap(bindingColumn+Math.Sign(delta),4);}else Adjust(selection-1,Math.Sign(delta));}
    }
    public void Activate(){
        if(localRankingsOpen){localRankingsOpen=false;return;}
        if(EditingLayout){HudEditor.Activate();return;}
        if(CustomizingHud){HudCustomization.Activate();return;}
        if(EditingHud)return;
        if(!IsOpen||BindingInputBlocked)return;
        if(bindingChoice){ActivateBindingChoice();return;}
        if(options.DisplayConfirmationPending){if(modalSelection==1)KeepDisplay();else options.RevertDisplay();return;}
        if(pending!=Command.None){if(modalSelection==1){queued=pending;pending=Command.None;}else pending=Command.None;return;}
        if(!showOptions){MainAction(selection);return;}
        if(selection==0){selection=1;return;}
        if(tab==2&&selection==5){if(FullTuneAvailable)queued=Command.FullTune;return;}
        if(tab==8&&selection==1){if(AttractOptions)Updates?.Activate();return;}
        if(tab==5&&selection==2){OpenRankings();return;}
        if(tab==6&&selection==1){queued=Command.Replays;return;}
        if(tab==7&&!hudSizesOpen){
            if(selection==1){OpenHudCustomization();return;}
            if(selection==2){OpenHudEditor();return;}
            if(selection==3){OpenHudSizes();return;}
        }
        if(wheelNavigation&&selection<=Rows){
            if(!wheelEditing){wheelEditing=true;return;}
            if(tab!=3||DeviceRowSelected){wheelEditing=false;return;}
        }
        if(selection<=Rows){if(tab==3){if(DeviceRowSelected)ChangeControllerDevice(1);else OpenBindingChoice((Idas3ControlBindings.ActionId)(selection-BindingFirstSelection),(Idas3ControlBindings.Slot)bindingColumn);}else Adjust(selection-1,1);return;}
        if(selection==Rows+1)ResetDefaults();
        else if(selection==Rows+2)Apply();else Back();
    }
    public void Back(){
        if(localRankingsOpen){localRankingsOpen=false;return;}
        if(EditingLayout){HudEditor.Back();return;}
        if(CustomizingHud){HudCustomization.Back();return;}
        if(EditingHud){HudEditor.Close(false);return;}
        if(!IsOpen)return;
        if(bindingChoice){bindingChoice=false;return;}
        if(bindings!=null&&bindings.IsCapturing){bindings.CancelCapture();notice="Binding unchanged.";return;}
        if(options.DisplayConfirmationPending){options.RevertDisplay();notice="Display change reverted.";return;}
        if(pending!=Command.None){pending=Command.None;return;}
        if(wheelEditing){wheelEditing=false;return;}
        if(hudSizesOpen){hudSizesOpen=false;selection=3;notice="";return;}
        if(showOptions&&selection!=0){selection=0;notice="";return;}
        if(AttractOptions){SetOpen(false);return;}
        if(showOptions){options.BeginEdit();bindings?.CancelEdit(false);showOptions=false;selection=1;notice="";return;}
        queued=Command.Resume;
    }
    public bool TryConsumeCommand(out Command command){command=queued;queued=Command.None;return command!=Command.None;}
    public void RequestDiagnosticCapture(RenderTexture target){
        if((!IsOpen&&!AttractPromptVisible)||target==null)throw new InvalidOperationException("A visible pause menu or attract prompt and render target are required.");
        diagnosticTarget=target;DiagnosticCaptureReady=false;
    }
    public void CancelDiagnosticCapture(){diagnosticTarget=null;}
    private bool BindingInputBlocked=>bindings!=null&&(bindings.IsCapturing||bindings.SuppressInput);
    private bool Modal=>bindingChoice||pending!=Command.None||options.DisplayConfirmationPending||(bindings!=null&&bindings.IsCapturing);
    private int BindingFirstSelection=>controllerDevices!=null?2:1;
    private bool DeviceRowSelected=>controllerDevices!=null&&selection==1;
    private int Rows=>hudSizesOpen?HudSizeGroups.Length:tab==8?1:tab==7?6:tab==6?4:tab==5?4:tab==0?6:tab==4?9:tab==2?7:tab==1?11:bindings!=null?Idas3ControlBindings.ActionCount+BindingFirstSelection-1:0;
    private static int Wrap(int value,int count)=>(value%count+count)%count;
    private void Update(){
        double now=Time.realtimeSinceStartupAsDouble;options?.Tick(now);
        if(options==null||!options.Current.showFps){frameRateSampleStart=now;frameRateSampleCount=0;return;}
        ++frameRateSampleCount;
        double elapsed=now-frameRateSampleStart;
        if(elapsed>=.25){
            double fps=frameRateSampleCount/elapsed;
            frameRateText=Math.Round(fps)+" FPS  /  "+(1000/fps).ToString("0.0",System.Globalization.CultureInfo.InvariantCulture)+" ms";
            frameRateSampleStart=now;frameRateSampleCount=0;
        }
    }
    private void OnDestroy(){if(controllerDevices!=null)controllerDevices.ActiveDeviceChanged-=ControllerDeviceChanged;if(IsOpen){Cursor.lockState=previousCursorLock;Cursor.visible=previousCursorVisible;}options?.RevertDisplay();bindings?.CancelCapture();}
    private void MainAction(int index){
        if(AttractOptions){Back();return;}
        if(index==0){queued=Command.Resume;return;}
        if(index==1){SelectTab(0);selection=0;return;}
        if(online){Confirm(index==2?Command.LeaveOnline:Command.Quit);return;}
        if(index==2){if(canRestart&&!online)Confirm(Command.Restart);return;}
        if(index==3){Confirm(canRetire?Command.Retire:Command.ReturnToCourse);return;}
        Confirm(Command.Quit);
    }
    private void Confirm(Command command){pending=command;modalSelection=0;}
    private void ChangeCategory(int delta){
        hudSizesOpen=false;
        tab=Wrap(tab+Math.Sign(delta),Tabs.Length);
        if(tab==3&&controllerDevices!=null)bindingColumn=controllerDevices.Controls.Count>0?3:0;
        if(tab==4)wheelFeedback?.RefreshDevices();
    }
    internal bool CategoryFocused=>showOptions&&selection==0;
    private void Apply(){
        if(tab==3){
            if(bindings==null){notice="Control bindings are unavailable.";return;}
            notice=bindings.ApplyDraft()?"CONTROLS SAVED — all edited device profiles":bindings.LastError??"Could not save controls.";return;
        }
        if(options.ApplyDraft()){
            modalSelection=0;notice=options.DisplayConfirmationPending?"Review the new display settings.":"OPTIONS SAVED";
        }else notice=options.LastError??"Could not apply options.";
    }
    private void ResetDefaults(){
        if(tab==3)bindings?.ResetDraft();else options.ResetDraft();
        notice="Defaults selected. Apply to save.";
    }
    public void BeginBindingCapture(Idas3ControlBindings.ActionId action,Idas3ControlBindings.Slot slot){
        if(bindings==null||BindingInputBlocked)return;
        if((int)action<0||(int)action>=Idas3ControlBindings.ActionCount||(int)slot<0||(int)slot>=4)return;
        if(slot==Idas3ControlBindings.Slot.Controller&&controllerDevices!=null&&controllerDevices.Controls.Count==0){notice="No controller active. Connect one or choose a connected device above.";return;}
        if(!IsOpen||!showOptions||tab!=3)SelectTab(3);
        selection=(int)action+BindingFirstSelection;bindingColumn=(int)slot;captureAction=action;captureSlot=slot;notice="";
        bindings.BeginCapture(action,slot,Time.realtimeSinceStartupAsDouble);
    }
    private void OpenBindingChoice(Idas3ControlBindings.ActionId action,Idas3ControlBindings.Slot slot){
        if(bindings==null||BindingInputBlocked)return;
        captureAction=action;captureSlot=slot;bindingChoiceSelection=0;bindingChoice=true;
    }
    private void ActivateBindingChoice(){
        bindingChoice=false;
        if(bindingChoiceSelection==0)BeginBindingCapture(captureAction,captureSlot);
        else if(bindingChoiceSelection==1){
            bool cleared=bindings.ClearDraft(captureAction,captureSlot);
            notice=cleared?"Binding cleared. Apply to save.":bindings.LastError??"Could not clear this binding.";
        }
    }
    public void SelectBindingColumn(int column){
        if(!IsOpen||BindingInputBlocked||column<0||column>3)return;
        if(!showOptions||tab!=3)SelectTab(3);
        bindingColumn=column;if(selection<BindingFirstSelection||selection>Rows)selection=BindingFirstSelection;
    }
    public void ChangeControllerDevice(int direction){
        if(controllerDevices==null||direction==0||BindingInputBlocked)return;
        var choices=controllerDevices.Choices;if(choices.Count==0)return;
        int at=0;for(int i=0;i<choices.Count;++i)if(choices[i].key==controllerDevices.SelectedKey){at=i;break;}
        selection=1;
        if(!controllerDevices.Select(choices[Wrap(at+Math.Sign(direction),choices.Count)].key))notice=controllerDevices.LastError??"Could not select that controller.";
    }
    private void KeepDisplay(){if(options.ConfirmDisplay())notice="OPTIONS SAVED";else notice=options.LastError??"Display change reverted.";}
    private void Adjust(int row,int direction){
        var v=options.Draft;
        if(tab==6){
            if(row==1)v.replayTimeAttack=!v.replayTimeAttack;
            if(row==2)v.replayOnline=!v.replayOnline;
            if(row==3)v.replayLegend=!v.replayLegend;
            return;
        }
        if(tab==0){
            if(row==0)v.masterVolume=Mathf.Clamp(v.masterVolume+direction*.05f,0,Idas3GameOptions.MaximumVolume);
            if(row==1)v.musicVolume=Mathf.Clamp(v.musicVolume+direction*.05f,0,Idas3GameOptions.MaximumVolume);
            if(row==2)v.engineVolume=Mathf.Clamp(v.engineVolume+direction*.05f,0,Idas3GameOptions.MaximumVolume);
            if(row==3)v.tireVolume=Mathf.Clamp(v.tireVolume+direction*.05f,0,Idas3GameOptions.MaximumVolume);
            if(row==4)v.effectsVolume=Mathf.Clamp(v.effectsVolume+direction*.05f,0,Idas3GameOptions.MaximumVolume);
            if(row==5)v.muteWhenUnfocused=!v.muteWhenUnfocused;
        }else if(tab==7){
            if(hudSizesOpen){
                if(row>=0&&row<HudSizeGroups.Length){int group=HudSizeGroups[row];v.SetHudSizePercent(group,v.HudSizePercent(group)+Math.Sign(direction));}
                notice="";return;
            }
            if(row==0){OpenHudCustomization();return;}
            if(row==1){OpenHudEditor();return;}
            if(row==2){OpenHudSizes();return;}
            if(row==3)v.minimapDisplay=Wrap(v.minimapDisplay+direction,3);
            if(row==4)v.SetHudSizePercent(5,v.HudSizePercent(5)+Math.Sign(direction));
            if(row==5)v.minimapZoom=Wrap(v.minimapZoom-direction,3);
        }else if(tab==1){
            if(row==0)v.displayMode=Wrap(v.displayMode+direction,3);
            if(row==1){var resolutions=options.AvailableResolutions;if(resolutions.Length==0)return;
                int at=Array.FindIndex(resolutions,item=>item.width==v.width&&item.height==v.height);
                var size=resolutions[Wrap(Math.Max(0,at)+direction,resolutions.Length)];v.width=size.width;v.height=size.height;}
            if(row==2)v.vSync=!v.vSync;
            if(row==3)v.frameRateLimit=FrameCaps[Wrap(Math.Max(0,Array.IndexOf(FrameCaps,v.frameRateLimit))+direction,FrameCaps.Length)];
            if(row==4)v.antiAliasing=AaValues[Wrap(Math.Max(0,Array.IndexOf(AaValues,v.antiAliasing))+direction,AaValues.Length)];
            if(row==5)options.SetPerformancePreset(Wrap(Idas3GameOptions.PerformancePreset(v)+direction,3));
            if(row==6)v.rainDetail=Wrap(v.rainDetail+direction,2);
            if(row==7)v.importedSceneryDetail=Wrap(v.importedSceneryDetail+direction,3);
            if(row==8)v.trackLighting=Wrap(v.trackLighting+direction,2);
            if(row==9)v.sunGlare=!v.sunGlare;
            if(row==10)v.showFps=!v.showFps;
        }else if(tab==2){
            if(row==0)v.defaultCamera=Wrap(v.defaultCamera+direction,CameraModes.Length);
            if(row==1)v.cameraFovPercent=Mathf.Clamp(v.cameraFovPercent+Math.Sign(direction),Idas3GameOptions.MinimumCameraFovPercent,Idas3GameOptions.MaximumCameraFovPercent);
            if(row==2)v.aiDifficulty=Wrap(v.aiDifficulty+direction,3);
            if(row==3)v.timeAttackGhost=!v.timeAttackGhost;
            if(row==5)v.romLanguage=Wrap(v.romLanguage+direction,2);
            if(row==6)v.customMenuLanguage=Wrap(v.customMenuLanguage+direction,3);
        }else if(tab==5){
            if(row==0)v.communityTimes=!v.communityTimes;
            if(row==2)v.discordPresence=!v.discordPresence;
            if(row==3)v.liveReplays=!v.liveReplays;
        }else if(tab==4){
            if(row==0)v.controllerResponse=Wrap(v.controllerResponse+direction,ControllerResponses.Length);
            if(row==1)v.SteeringDeadzone=Mathf.Clamp(Mathf.Round(v.SteeringDeadzone*100)+direction,0,30)/100f;
            if(row==2)v.steeringSmoothing=Mathf.Clamp(Mathf.Round(v.steeringSmoothing*100)+direction,0,100)/100f;
            if(row==3)v.wheelForceFeedback=!v.wheelForceFeedback;
            if(row==4&&wheelFeedback!=null){
                var choices=wheelFeedback.Choices;if(choices.Count>0){
                    int at=0;for(int i=0;i<choices.Count;++i)if(choices[i].id==v.wheelFeedbackDevice){at=i;break;}
                    v.wheelFeedbackDevice=choices[Wrap(at+direction,choices.Count)].id;
                }
            }
            if(row==5)v.wheelFeedbackStrength=Mathf.Clamp(Mathf.Round(v.wheelFeedbackStrength*100)+direction,0,100)/100f;
            if(row==6)v.wheelFeedbackInvert=!v.wheelFeedbackInvert;
            if(row==7)v.controllerVibration=!v.controllerVibration;
            if(row==8)v.controllerVibrationStrength=Mathf.Clamp(Mathf.Round(v.controllerVibrationStrength*100)+direction,0,100)/100f;
        }
        notice="";
    }
    private void Styles(){
        if(label!=null)return;
        label=Theme.Type(16);
        small=Theme.Type(13);
        wrapped=new GUIStyle(small){wordWrap=true,alignment=TextAnchor.UpperLeft};
        heading=Theme.Type(20,FontStyle.Bold);
        title=Theme.Type(26,FontStyle.Bold);
        leftAction=Theme.Type(17);
        courseLabel=Theme.Type(14,FontStyle.Normal,TextAnchor.MiddleRight);
        button=Theme.Type(15,FontStyle.Bold,TextAnchor.MiddleCenter);
        bindingButton=new GUIStyle(button){fontSize=13};
        attractPromptStyle=new GUIStyle(button){fontSize=13};
    }
    private static void Fill(Rect rect,Color color)=>Theme.Fill(rect,color);
    private static void Frame(Rect rect,Color color)=>Theme.Border(rect,color);
    private void Text(Rect rect,string value,GUIStyle style,Color? color=null,bool translate=true)
        =>Theme.Text(rect,value,style,color??(style==small||style==wrapped?Muted:Color.white),translate);
    private bool Button(Rect rect,string value,bool active=false,bool enabled=true,bool primary=false,GUIStyle textStyle=null){
        bool before=GUI.enabled;GUI.enabled=before&&enabled;
        bool plain=value=="×"||value=="‹"||value=="›"||value=="-"||value=="+";
        try{return Theme.Button(rect,value,textStyle??button,active,primary,plain);}
        finally{GUI.enabled=before;}
    }
    private void OnGUI(){
        if(HudEditor!=null&&HudEditor.IsOpen)return;
        if(options==null)return;
        if(Updates!=null&&Updates.WindowVisible)return;
        if(!IsOpen&&(!AttractPromptVisible&&!options.Current.showFps||Event.current.type!=EventType.Repaint))return;
        // The host polls keyboard/gamepad input and forwards one menu action.
        // Consume IMGUI keys before focused buttons or sliders can handle the
        // same key again. Pointer events still reach the normal GUI controls.
        if(IsOpen&&(Event.current.type==EventType.KeyDown||Event.current.type==EventType.KeyUp))Event.current.Use();
        Styles();
        var oldMatrix=GUI.matrix;GUI.depth=-11000;
        bool diagnostic=(IsOpen||AttractPromptVisible)&&diagnosticTarget!=null&&Event.current.type==EventType.Repaint;
        var previousTarget=RenderTexture.active;
        if((IsOpen||AttractPromptVisible)&&Event.current.type==EventType.Repaint)++DiagnosticRepaints;
        if(diagnostic){RenderTexture.active=diagnosticTarget;GL.PushMatrix();GL.LoadPixelMatrix(0,Screen.width,Screen.height,0);}
        try{
            if(CustomizingHud){HudCustomization.Draw(wheelNavigation);return;}
            if(!IsOpen){
                if(AttractPromptVisible)DrawAttractPrompt();
                GUI.matrix=oldMatrix;
                if(options.Current.showFps&&frameRateText.Length>0){
                    var box=new Rect(Screen.width*.5f-75,8,150,25);Fill(box,new Color(0,0,0,.72f));
                    Text(box,frameRateText,button);
                }
                return;
            }
            bool compact=!showOptions&&!localRankingsOpen;
            float width=compact?410:Width,height=compact?364:Height;
            Fill(new Rect(0,0,Screen.width,Screen.height),Theme.Shade);
            float scale=Mathf.Min(1.5f,Mathf.Min(Screen.width/(Width+32),Screen.height/(Height+24)));
            GUI.matrix=Matrix4x4.TRS(new Vector3((Screen.width-width*scale)*.5f,(Screen.height-height*scale)*.5f,0),Quaternion.identity,new Vector3(scale,scale,1));
            if(Modal){
                GUI.matrix=Matrix4x4.TRS(new Vector3((Screen.width-Width*scale)*.5f,(Screen.height-Height*scale)*.5f,0),Quaternion.identity,new Vector3(scale,scale,1));
                if(bindingChoice)BindingChoiceView();
                else if(bindings!=null&&bindings.IsCapturing)BindingCaptureView();
                else if(options.DisplayConfirmationPending)DisplayConfirmation();
                else ExitConfirmation();
                return;
            }
            Theme.Glass(new Rect(0,0,width,height));
            Text(new Rect(28,15,compact?180:520,46),compact?online?"RACE MENU":"PAUSED":AttractOptions?"GAME SETTINGS":"OPTIONS",title);
            if(compact)Text(new Rect(205,21,142,36),courseName,courseLabel,Muted,false);
            else if(Updates!=null&&Updates.State==Idas3Updates.CheckState.Available)
                Text(new Rect(570,21,398,36),"UPDATE AVAILABLE — UPDATES",courseLabel);
            else if(!AttractOptions)Text(new Rect(570,21,398,36),online?"LIVE RACE CONTINUES":courseName,courseLabel,Muted,online);
            Fill(new Rect(26,74,width-52,1),Theme.Rule);
            if(Button(new Rect(width-54,21,34,34),"×")){Back();if(!IsOpen)return;}
            bool enabled=GUI.enabled;GUI.enabled=enabled&&!BindingInputBlocked;
            if(localRankingsOpen)LocalRankingsView();else if(showOptions)OptionsView();else MainView();
            GUI.enabled=enabled;
            if(!compact){
                Fill(new Rect(26,632,Width-52,1),Edge);
                string hint=wheelNavigation?Idas3MenuLocalization.T("STEERING: SELECT\nACCEL: EDIT / DONE\nBRAKE: BACK\nAPPLY to save").Replace("\n","    "):
                    showOptions&&tab==3?"↑ ↓  DEVICE / ACTION    ← →  DEVICE / SLOT    ENTER / A  REBIND    ESC / B  BACK":
                    "↑ ↓  SELECT    ← →  CHANGE    ENTER / A  CONFIRM    ESC / B  BACK";
                Text(new Rect(30,643,978,24),hint,small);
            }
        }finally{
            GUI.matrix=oldMatrix;
            if(diagnostic){GL.PopMatrix();RenderTexture.active=previousTarget;diagnosticTarget=null;DiagnosticCaptureReady=true;}
        }
    }
    private void DrawAttractPrompt(){
        var safe=Screen.safeArea;
        safe=safe.width>0&&safe.height>0?new Rect(safe.x,Screen.height-safe.yMax,safe.width,safe.height):new Rect(0,0,Screen.width,Screen.height);
        // Size this secondary hint in screen pixels, independently of the large
        // arcade artwork. Integer bounds and real padding protect glyph edges.
        float scale=Mathf.Clamp(safe.height/720f,.75f,2f);
        float margin=Mathf.Ceil(16*scale),padding=Mathf.Ceil(10*scale);
        float artworkScale=Mathf.Min(Screen.width/640f,Screen.height/480f);
        float artworkLeft=(Screen.width-640*artworkScale)*.5f;
        float left=Mathf.Max(safe.xMin+margin,artworkLeft+180*artworkScale);
        float right=Mathf.Floor(safe.xMax-margin),bottom=Mathf.Floor(safe.yMax-12*scale);
        float available=right-left-2*padding;
        if(available<=0)return;
        attractPromptStyle.fontSize=Mathf.Clamp(Mathf.RoundToInt(13*scale),10,20);
        string text=Idas3MenuLocalization.Format("HOLD {0} FOR OPTIONS",attractControlLabel.ToUpperInvariant());
        var content=new GUIContent(text);
        var promptStyle=Idas3MenuLocalization.Style(attractPromptStyle);
        Vector2 size=promptStyle.CalcSize(content);
        while(size.x>available&&attractPromptStyle.fontSize>6){
            --attractPromptStyle.fontSize;promptStyle.fontSize=attractPromptStyle.fontSize;size=promptStyle.CalcSize(content);
        }
        float width=Mathf.Ceil(size.x)+2*padding,height=Mathf.Ceil(size.y)+Mathf.Ceil(8*scale)+2;
        var rect=new Rect(right-width,bottom-height,width,height);
        GUI.matrix=Matrix4x4.identity;
        Theme.Window(rect);
        Text(new Rect(rect.x+padding-2,rect.y+2,rect.width-2*padding+4,rect.height-4),text,attractPromptStyle,Color.white);
        if(Updates!=null&&Updates.State==Idas3Updates.CheckState.Available){
            var updateRect=new Rect(rect.x,rect.y-height-4,rect.width,height);
            Theme.Window(updateRect);
            Text(new Rect(updateRect.x+padding-2,updateRect.y+2,updateRect.width-2*padding+4,updateRect.height-4),"UPDATE AVAILABLE — OPTIONS > UPDATES",attractPromptStyle,Color.white);
        }
        if(AttractHoldProgress>0){
            Fill(new Rect(rect.x,rect.yMax-2,rect.width,2),Edge);
            Fill(new Rect(rect.x,rect.yMax-2,Mathf.Round(rect.width*AttractHoldProgress),2),Red);
        }
    }
    private static readonly string[] SoloActions={"RESUME","OPTIONS","RESTART RACE","RETURN TO COURSE SELECT","QUIT GAME"};
    private static readonly string[] OnlineActions={"RESUME","OPTIONS","LEAVE ONLINE BATTLE","QUIT GAME"};
    private void MainView(){
        var actions=online?OnlineActions:SoloActions;
        for(int i=0;i<actions.Length;++i){
            bool allowed=online||i!=2||canRestart;
            var rect=new Rect(24,92+i*50,362,44);
            string action=!online&&i==3&&canRetire?"RETIRE RACE":actions[i];
            Theme.Control(rect,selection==i,allowed,plain:true);
            Text(new Rect(rect.x+15,rect.y,rect.width-30,rect.height),action,leftAction,allowed?Color.white:Theme.Disabled);
            if(GUI.Button(rect,GUIContent.none,GUIStyle.none)&&allowed)MainAction(i);
        }
        if(online)Text(new Rect(29,303,352,35),"LIVE RACE CONTINUES",small);
    }
    private void OptionsView(){
        for(int i=0;i<Tabs.Length;++i){
            var rect=new Rect(26,103+i*47,215,40);
            if(tab==i&&selection!=0)Fill(new Rect(rect.x,rect.y+5,2,rect.height-10),Red);
            Theme.Control(rect,tab==i&&selection==0,plain:true);
            Text(new Rect(rect.x+13,rect.y,rect.width-20,rect.height),Tabs[i],label,i==tab?Color.white:Muted);
            if(GUI.Button(rect,GUIContent.none,GUIStyle.none))SelectTab(i);
        }
        Fill(new Rect(258,102,1,442),Edge);
        Text(new Rect(290,107,660,38),hudSizesOpen?"HUD & MAP / SIZES":tab==3?"CONTROLLER & KEYBOARD":Tabs[tab],heading);
        Fill(new Rect(290,161,692,1),Edge);
        if(wheelEditing)Text(new Rect(758,110,224,32),"STEERING: CHANGE",courseLabel);
        var v=options.Draft;
        if(tab==0){
            VolumeRow(0,"MASTER",v.masterVolume,value=>v.masterVolume=value);
            VolumeRow(1,"MUSIC",v.musicVolume,value=>v.musicVolume=value);
            VolumeRow(2,"ENGINE",v.engineVolume,value=>v.engineVolume=value);
            VolumeRow(3,"TIRE SQUEAL",v.tireVolume,value=>v.tireVolume=value);
            VolumeRow(4,"EFFECTS / VOICES",v.effectsVolume,value=>v.effectsVolume=value);
            ChoiceRow(5,"MUTE WHEN UNFOCUSED",v.muteWhenUnfocused?"ON":"OFF");
        }else if(hudSizesOpen){
            for(int row=0;row<HudSizeGroups.Length;++row)ChoiceRow(row,HudSizeNames[row],v.HudSizePercent(HudSizeGroups[row])+"%");
        }else if(tab==7){
            if(Button(new Rect(282,197,692,39),"HUD APPEARANCE",selection==1)){selection=1;OpenHudCustomization();}
            if(Button(new Rect(282,256,692,39),"EDIT HUD LAYOUT",selection==2)){selection=2;OpenHudEditor();}
            if(Button(new Rect(282,315,692,39),"HUD SIZES",selection==3))OpenHudSizes();
            ChoiceRow(3,"MINIMAP DISPLAY",new[]{"MAP","WATER CUP","OFF"}[v.minimapDisplay]);
            ChoiceRow(4,"MAP / WATER CUP SIZE",v.HudSizePercent(5)+"%");
            ChoiceRow(5,"MINIMAP ZOOM OUT",new[]{"WIDEST (50%)","WIDER (75%)","ORIGINAL"}[v.minimapZoom]);
        }else if(tab==1){
            ChoiceRow(0,"DISPLAY MODE",DisplayModes[v.displayMode]);ChoiceRow(1,"RESOLUTION",v.width+" × "+v.height);
            ChoiceRow(2,"VERTICAL SYNC",v.vSync?"ON":"OFF");ChoiceRow(3,"FRAME LIMIT",v.frameRateLimit==0?"UNLIMITED":v.frameRateLimit+" FPS");
            ChoiceRow(4,"ANTI-ALIASING",v.antiAliasing==0?"OFF":v.antiAliasing+"× MSAA");
            int preset=Idas3GameOptions.PerformancePreset(v);
            ChoiceRow(5,"QUALITY PRESET",preset<0?"CUSTOM":new[]{"ORIGINAL","BALANCED","LOW"}[preset]);
            ChoiceRow(6,"WEATHER & SPRAY",new[]{"FULL","REDUCED"}[v.rainDetail]);
            ChoiceRow(7,"IMPORTED SCENERY",new[]{"ORIGINAL","BALANCED","LOW"}[v.importedSceneryDetail]);
            ChoiceRow(8,"TRACK LIGHTING",v.trackLighting==0?"ORIGINAL":"BALANCED");
            ChoiceRow(9,"SUN GLARE",v.sunGlare?"ON":"OFF");
            ChoiceRow(10,"SHOW FRAME RATE",v.showFps?"ON":"OFF");
            Text(new Rect(288,522,687,20),v.vSync?"Turn off VSync to use the frame limit.":"Display changes must be confirmed within 15 seconds.",small);
        }else if(tab==2){
            ChoiceRow(0,"DEFAULT CAMERA",CameraModes[v.defaultCamera]);
            FovRow(1,v);
            ChoiceRow(2,"AI DRIVER DIFFICULTY",new[]{"NORMAL","HARD (+5% PACE)","EXPERT (+10% PACE)"}[v.aiDifficulty]);
            ChoiceRow(3,"TIME ATTACK GHOST",v.timeAttackGhost?"ON":"OFF");
            Text(new Rect(290,RowY(4)+5,294,31),"FULL TUNE",label);
            if(Button(new Rect(595,RowY(4)+2,387,35),"999999 POINTS + UPGRADES",selection==5,FullTuneAvailable)){selection=5;queued=Command.FullTune;}
            ChoiceRow(5,"ROM LANGUAGE",v.romLanguage==1?"JAPANESE":"ENGLISH");
            ChoiceRow(6,"CUSTOM MENU LANGUAGE",Idas3MenuLocalization.LanguageNames[v.customMenuLanguage],false);
            string help=selection==5?(FullTuneAvailable?"Choose a save, then a make and car for upgrades.":"Finish the current screen and leave online play to use Full Tune."):
                selection==4?"Race your best saved run. New bests are saved with the ghost off, too.":
                selection==3?"Legend of the Streets only. Bunta Challenge keeps its original difficulty.":
                selection==2?"100% keeps each camera's original view. Higher values show more road. Apply to save.":"";
            if(selection==6)help=Idas3MenuLocalization.Format(
                "Running {0}. Apply and restart to switch ROMs. First use requires the matching disc and security file.",
                Idas3MenuLocalization.T(options.JapaneseDisc?"JAPANESE":"ENGLISH"));
            if(selection==7)help="Choose the language for pause, online, music and other Reimagined menus. Apply to change it now.";
            Text(new Rect(288,485,687,56),help,wrapped);
        }else if(tab==5){
            ChoiceRow(0,"COMMUNITY TIMES",v.communityTimes?"ON":"OFF");
            if(Button(new Rect(282,256,692,39),UseLocalRankings?"LOCAL LEADERBOARD":"VIEW LEADERBOARDS",selection==2)){selection=2;OpenRankings();}
            ChoiceRow(2,"DISCORD RICH PRESENCE",v.discordPresence?"ON":"OFF");
            ChoiceRow(3,"LIVE REPLAYS",v.liveReplays?"ON":"OFF");
            Text(new Rect(288,436,681,48),selection==4?"While queued on a built-in course, share your live run, online name and battle level on other players' attract screens.":selection==3?"Shows your game activity in the Discord desktop app.":UseLocalRankings?"Local rankings include Time Attack results from every save slot on this installation.":"Community Times shares race times only. Replays stay on this computer. Turning sharing off stops new submissions; posted times remain.",wrapped);
            Text(new Rect(288,490,681,45),CommunityStatus,wrapped);
        }else if(tab==6){
            if(Button(new Rect(282,197,692,39),"OPEN REPLAY LIBRARY",selection==1))queued=Command.Replays;
            ChoiceRow(1,"TIME ATTACK",v.replayTimeAttack?"ON":"OFF");
            ChoiceRow(2,"ONLINE BATTLES",v.replayOnline?"ON":"OFF");
            ChoiceRow(3,"LEGEND OF THE STREETS",v.replayLegend?"ON":"OFF");
            Text(new Rect(288,436,681,40),"Recording choices apply to the next race. You can share Time Attack results with recording turned off.",wrapped);
            Text(new Rect(288,481,681,55),ReplayStatus,wrapped);
        }else if(tab==3)ControlsView();
        else if(tab==4){
            Text(new Rect(290,182,681,22),"STEERING RESPONSE",small);
            ChoiceRow(0,"RESPONSE PROFILE",ControllerResponses[v.controllerResponse]);
            SliderRow(1,"DEADZONE",v.SteeringDeadzone,.3f,value=>v.SteeringDeadzone=value);
            SliderRow(2,"SMOOTHING",v.steeringSmoothing,1,value=>v.steeringSmoothing=value);
            Text(new Rect(290,310,681,22),"WHEEL FORCE FEEDBACK",small);
            ChoiceRow(3,"FORCE FEEDBACK",v.wheelForceFeedback?"ON":"OFF");
            ChoiceRow(4,"DEVICE",WheelDeviceName(v.wheelFeedbackDevice));
            SliderRow(5,"STRENGTH",v.wheelFeedbackStrength,1,value=>v.wheelFeedbackStrength=value);
            ChoiceRow(6,"INVERT FORCE",v.wheelFeedbackInvert?"ON":"OFF");
            ChoiceRow(7,"CONTROLLER VIBRATION",v.controllerVibration?"ON":"OFF");
            SliderRow(8,"VIBRATION STRENGTH",v.controllerVibrationStrength,1,value=>v.controllerVibrationStrength=value);
            Text(new Rect(288,528,693,22),selection>=8?"Vibration uses the active controller. Pausing or losing focus stops it.":selection<=3?"Deadzone is saved separately for each response profile.":wheelFeedback?.StatusText??"Wheel feedback is unavailable.",wrapped);
        }else if(tab==8){
            if(Button(new Rect(282,197,692,43),Updates?.ButtonLabel??"CHECK FOR UPDATES",selection==1,AttractOptions&&Updates!=null&&Updates.CanActivate)){selection=1;Updates.Activate();}
            Text(new Rect(288,273,681,70),!AttractOptions?"Return to the title screen to check for updates.":Updates?.Message??"Update checking is unavailable.",wrapped);
            Text(new Rect(288,367,681,30),"INSTALLED VERSION",small);
            Text(new Rect(288,398,681,40),"v"+Idas3CommunityTimes.ShownVersion,label);
        }
        bool unsaved=tab==3?bindings!=null&&bindings.HasUnsavedChanges:options.HasUnsavedChanges;
        string error=tab==3?bindings?.LastError:options.LastError;
        string captureError=tab==3?bindings?.CaptureError:null;
        string status=!string.IsNullOrEmpty(error)?error:!string.IsNullOrEmpty(captureError)?captureError:!string.IsNullOrEmpty(notice)?notice:tab==3&&!string.IsNullOrEmpty(bindings?.LastNotice)?bindings.LastNotice:unsaved?"UNSAVED CHANGES — APPLY to save; leaving settings discards changes.":"";
        if(status.Length>0)
            Text(new Rect(281,552,725,25),status,small,Color.white);
        if(Button(new Rect(286,581,183,38),"RESET DEFAULTS",selection==Rows+1)){
            ResetDefaults();
        }
        if(Button(new Rect(634,581,167,38),"APPLY",selection==Rows+2,true,true))Apply();
        if(Button(new Rect(814,581,168,38),"BACK",selection==Rows+3))Back();
    }
    private void VolumeRow(int row,string name,float value,Action<float> set){
        float y=200+row*56;var rect=new Rect(278,y-5,714,55);if(selection==row+1)Frame(rect,Red);
        Text(new Rect(290,y+5,231,32),name,label);
        float before=value;value=Theme.Slider(new Rect(557,y+11,317,20),value,0,Idas3GameOptions.MaximumVolume);
        if(!Mathf.Approximately(before,value)){selection=row+1;set(value);notice="";}
        Text(new Rect(900,y+5,78,33),Mathf.RoundToInt(value*100)+"%",button);
    }
    private string WheelDeviceName(string id){
        if(wheelFeedback!=null)foreach(var choice in wheelFeedback.Choices)if(choice.id==id)return choice.name;
        return string.IsNullOrEmpty(id)?"AUTOMATIC":"DISCONNECTED DEVICE";
    }
    private bool CompactRows=>tab==1||tab==2||tab==4||hudSizesOpen;
    private float RowY(int row)=>tab==2?194+row*41:tab==4?(row<3?208+row*32:336+(row-3)*32):tab==1?194+row*29:CompactRows?194+row*36:194+row*59;
    private void FovRow(int row,Idas3GameOptions.Values value){
        float y=RowY(row);
        if(selection==row+1)Frame(new Rect(278,y,714,35),Red);
        Text(new Rect(290,y,294,35),"FIELD OF VIEW",label);
        if(Button(new Rect(595,y+2,34,29),"-")){selection=row+1;Adjust(row,-1);}
        float next=Theme.Slider(new Rect(643,y+8,208,20),value.cameraFovPercent,Idas3GameOptions.MinimumCameraFovPercent,Idas3GameOptions.MaximumCameraFovPercent);
        int percent=Mathf.RoundToInt(next);
        if(percent!=value.cameraFovPercent){selection=row+1;value.cameraFovPercent=percent;notice="";}
        Text(new Rect(855,y+5,85,29),value.cameraFovPercent+"%",button);
        if(Button(new Rect(948,y+2,34,29),"+")){selection=row+1;Adjust(row,1);}
    }
    private void SliderRow(int row,string name,float value,float maximum,Action<float> set){
        float y=RowY(row);bool compact=CompactRows;
        if(selection==row+1)Frame(new Rect(278,y,714,tab==4?31:compact?35:49),Red);
        Text(new Rect(290,y,294,tab==4?31:compact?35:49),name,label);
        float next=Theme.Slider(new Rect(595,y+(compact?6:14),279,20),value,0,maximum);
        if(!Mathf.Approximately(next,value)){selection=row+1;set(Mathf.Round(next*100)/100f);notice="";}
        Text(new Rect(899,y+(tab==4?3:compact?5:8),79,tab==4?26:33),Mathf.RoundToInt(next*100)+"%",button);
    }
    private void ChoiceRow(int row,string name,string value,bool translateValue=true){
        float y=RowY(row),height=tab==1?28:tab==4?31:CompactRows?35:49;
        if(selection==row+1)Frame(new Rect(278,y,714,height),Red);
        Text(new Rect(290,y,294,height),name,label);
        if(Button(new Rect(595,y+1,34,height-2),"‹")){selection=row+1;Adjust(row,-1);}
        Text(new Rect(636,y,304,height),value,button,translate:translateValue);
        if(Button(new Rect(948,y+1,34,height-2),"›")){selection=row+1;Adjust(row,1);}
    }
    private void ControlsView(){
        if(bindings==null){Text(new Rect(288,206,690,45),"Control bindings are unavailable.",wrapped);return;}
        bool deviceControls=controllerDevices!=null;
        if(deviceControls){
            var choices=controllerDevices.Choices;int selected=-1;
            for(int i=0;i<choices.Count;++i)if(choices[i].key==controllerDevices.SelectedKey){selected=i;break;}
            string choice=selected>=0?choices[selected].label:controllerDevices.SelectedKey;
            Text(new Rect(288,190,83,23),"DEVICE",small);
            if(Button(new Rect(378,183,34,31),"‹",DeviceRowSelected,choices.Count>1))ChangeControllerDevice(-1);
            if(Button(new Rect(420,183,520,31),choice,DeviceRowSelected,choices.Count>1))ChangeControllerDevice(1);
            if(Button(new Rect(948,183,34,31),"›",DeviceRowSelected,choices.Count>1))ChangeControllerDevice(1);
            string active=controllerDevices.Controls.Count>0?Idas3MenuLocalization.Format(controllerDevices.UsingFallback?"TEMPORARY DEVICE / {0}":"ACTIVE / {0}",controllerDevices.ActiveName):controllerDevices.SelectedKey=="keyboard"?"Keyboard only. Select a controller above to edit its bindings.":"Controller disconnected. Keyboard controls remain available.";
            Text(new Rect(288,218,694,22),active,small);
        }
        float headerY=deviceControls?241:192,firstY=deviceControls?270:220,rowHeight=deviceControls?25:29;
        Text(new Rect(288,headerY,169,23),"ACTION",small);
        string[] columns={"KEYBOARD 1","KEYBOARD 2","KEYBOARD 3","CONTROLLER"};
        for(int col=0;col<4;++col)if(Button(new Rect(col==3?804:462+col*114,headerY,col==3?180:110,24),columns[col],bindingColumn==col,true,false,bindingButton))SelectBindingColumn(col);
        float viewHeight=deviceControls?248:288;
        if(selection!=lastBindingSelection){
            int index=selection-BindingFirstSelection;
            if(index>=0&&index<Idas3ControlBindings.ActionCount){
                float top=index*rowHeight;
                if(top<bindingScroll.y)bindingScroll.y=top;
                else if(top+rowHeight>bindingScroll.y+viewHeight)bindingScroll.y=top+rowHeight-viewHeight;
            }
            lastBindingSelection=selection;
        }
        bindingScroll=GUI.BeginScrollView(new Rect(280,firstY,724,viewHeight),bindingScroll,
            new Rect(280,firstY,706,Idas3ControlBindings.ActionCount*rowHeight),false,true);
        for(int row=0;row<Idas3ControlBindings.ActionCount;++row){
            float y=firstY+row*rowHeight;var action=(Idas3ControlBindings.ActionId)row;
            Text(new Rect(288,y+5,169,23),Idas3ControlBindings.ActionName(action),small,selection==row+BindingFirstSelection?Color.white:Muted);
            for(int col=0;col<4;++col){
                var slot=(Idas3ControlBindings.Slot)col;
                var cell=new Rect(col==3?804:462+col*114,y,col==3?180:110,deviceControls?23:26);
                if(Button(cell,bindings.BindingName(action,slot),selection==row+BindingFirstSelection&&bindingColumn==col,!deviceControls||col!=3||controllerDevices.Controls.Count>0,false,bindingButton))OpenBindingChoice(action,slot);
            }
        }
        GUI.EndScrollView();
        Text(new Rect(288,deviceControls?524:514,702,18),"Gear 1–6: Manual. Start: digital buttons only. Scroll for more. APPLY saves all devices.",small);
    }
    private void BindingChoiceView(){
        ModalFrame(Idas3ControlBindings.ActionName(captureAction).ToUpperInvariant(),"Choose REBIND to assign a control, CLEAR to remove this slot, or BACK.\n"+
            (captureAction==Idas3ControlBindings.ActionId.Start?"Start accepts controller buttons and ordinary keyboard keys; axes and pedals are unavailable.":"Rebinding waits up to 15 seconds. Leave controls at rest to cancel without assigning anything."));
        string[] choices={"REBIND","CLEAR","BACK"};
        for(int i=0;i<3;++i)if(Button(new Rect(247+i*184,404,174,48),choices[i],bindingChoiceSelection==i)){bindingChoiceSelection=i;ActivateBindingChoice();}
    }
    private void BindingCaptureView(){
        bool controller=captureSlot==Idas3ControlBindings.Slot.Controller;
        string slot=controller?Idas3MenuLocalization.Format("CONTROLLER / {0}",controllerDevices?.ActiveName??bindings.ActiveControllerProfileLabel):Idas3MenuLocalization.Format("KEYBOARD {0} / shared across devices",(int)captureSlot+1);
        string prompt=!string.IsNullOrEmpty(bindings.CaptureError)?bindings.CaptureError:bindings.CapturePrompt;
        ModalFrame(Idas3MenuLocalization.Format("REBIND {0}",Idas3MenuLocalization.T(Idas3ControlBindings.ActionName(captureAction))),slot+"\n"+Idas3MenuLocalization.T(prompt)+"\n"+Idas3MenuLocalization.T(controller?"Assigned controller controls swap actions. APPLY saves your changes.":"Esc cancels. Keyboard conflicts must be cleared before reassignment."));
        if(Button(new Rect(247,404,253,48),"CLEAR SLOT")){
            bool cleared=bindings.ClearDraft(captureAction,captureSlot);bindings.CancelCapture();
            notice=cleared?"Binding cleared. Apply to save.":bindings.LastError??"Could not clear this binding.";
        }
        if(Button(new Rect(519,404,274,48),"CANCEL",true)){
            bindings.CancelCapture();notice="Binding unchanged.";
        }
    }
    private void ModalFrame(string headingText,string body){
        Theme.Glass(new Rect(218,202,604,278));
        Text(new Rect(248,229,545,44),headingText,heading);
        Text(new Rect(248,287,539,88),body,wrapped);
    }
    private void DisplayConfirmation(){
        ModalFrame("KEEP THESE DISPLAY SETTINGS?",Idas3MenuLocalization.Format("Confirm within {0} seconds.\nUnconfirmed changes will be reverted automatically.",Mathf.CeilToInt((float)options.SecondsRemaining)));
        if(Button(new Rect(247,404,253,48),"REVERT",modalSelection==0))options.RevertDisplay();
        if(Button(new Rect(519,404,274,48),"KEEP CHANGES",modalSelection==1,true,true))KeepDisplay();
    }
    private void ExitConfirmation(){
        bool retiring=pending==Command.Retire||(pending==Command.ReturnToCourse&&canRetire);
        string headingText=retiring?"RETIRE THIS RACE?":pending==Command.Restart?"RESTART THIS RACE?":pending==Command.Quit?"QUIT INITIAL D?":pending==Command.LeaveOnline?"LEAVE THIS ONLINE BATTLE?":"RETURN TO COURSE SELECT?";
        string body=retiring?"This counts as a time-out loss. After the results and rival dialogue, you can retry or choose another course.":pending==Command.LeaveOnline?"You will disconnect from the other driver and leave this battle.":online?"You will disconnect from the other driver. Your saved settings and progress will remain.":"The current race attempt will be discarded. Your saved progress will remain.";
        ModalFrame(headingText,body);
        if(Button(new Rect(247,404,253,48),"CANCEL",modalSelection==0))pending=Command.None;
        if(Button(new Rect(519,404,274,48),"CONFIRM",modalSelection==1,true,true)){queued=pending;pending=Command.None;}
    }
}
