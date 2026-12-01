// pcbjam WASM addition — see pcbjam_read_only.h.

#include <pcbjam_read_only.h>
#include <pcbjam_editor_events.h>

#include <atomic>
#include <set>
#include <string>

namespace PCBJAM_READ_ONLY
{

static std::atomic<bool> g_readOnly{ false };


void Set( bool aReadOnly )
{
    g_readOnly.store( aReadOnly );

    // fork-on-edit: from the first lock on, a link of a dialog that would run a swallowed
    // action and then go on regardless is answered before the dialog sees the click.
    if( aReadOnly )
        PCBJAM_EDITOR_EVENTS::WatchLockedLinks();
}


bool IsReadOnly()
{
    return g_readOnly.load();
}


bool IsActionAllowed( const std::string& aActionName )
{
    // View-only allowlist, exact names (see the header for why no prefixes).
    // Everything here is a COMMON_TOOLS/ZOOM_TOOL view action or tool-system
    // plumbing; nothing mutates the document.
    static const std::set<std::string> allowed = {
        // Zoom (COMMON_TOOLS + ZOOM_TOOL, common/tool/common_tools.cpp)
        "common.Control.zoomRedraw",
        "common.Control.zoomIn",
        "common.Control.zoomOut",
        "common.Control.zoomInCenter",
        "common.Control.zoomOutCenter",
        "common.Control.zoomCenter",
        "common.Control.zoomFitScreen",
        "common.Control.zoomFitObjects",
        "common.Control.zoomPreset",
        "common.Control.zoomTool",
        "common.Control.centerContents",

        // Pan / keyboard cursor
        "common.Control.panUp",
        "common.Control.panDown",
        "common.Control.panLeft",
        "common.Control.panRight",
        "common.Control.cursorUp",
        "common.Control.cursorDown",
        "common.Control.cursorLeft",
        "common.Control.cursorRight",
        "common.Control.cursorUpFast",
        "common.Control.cursorDownFast",
        "common.Control.cursorLeftFast",
        "common.Control.cursorRightFast",

        // Grid / units / display prefs (view-only state)
        "common.Control.gridNext",
        "common.Control.gridPrev",
        "common.Control.gridPreset",
        "common.Control.gridFast1",
        "common.Control.gridFast2",
        "common.Control.gridFastCycle",
        "common.Control.toggleGrid",
        "common.Control.imperialUnits",
        "common.Control.metricUnits",
        "common.Control.mils",
        "common.Control.toggleUnits",
        "common.Control.togglePolarCoords",
        "common.Control.resetLocalCoords",
        "common.Control.toggleCursor",
        "common.Control.cursorSmallCrosshairs",
        "common.Control.cursorFullCrosshairs",
        "common.Control.cursor45Crosshairs",
        "common.Control.highContrastMode",
        "common.Control.highContrastModeCycle",

        // Tool-system plumbing: Esc, menu state refresh, and the selection
        // tool's activation/idle loop. Selection itself is ALLOWED for
        // viewers (viewer-panels — the inspector panel reads it); the tool's
        // mutating follow-ups (move/properties/delete) are actions this
        // gate swallows.
        // 3D viewer (read-only-viewer 3D entry, session menu → kicadShow3DViewer):
        // opening the viewer frame, and every action of the frame's OWN tool
        // manager, which funnels through the same gate. All of them are camera /
        // render-preference state or image export; none can reach the board.
        "common.Control.show3DViewer",
        "3DViewer.Control",
        "3DViewer.Control.reloadBoard",
        "3DViewer.Control.toggleRaytacing",
        "3DViewer.Control.copyToClipboard",
        "3DViewer.Control.exportImage",
        "3DViewer.Control.pivotCenter",
        "3DViewer.Control.rotateXclockwise",
        "3DViewer.Control.rotateXcounterclockwise",
        "3DViewer.Control.rotateYclockwise",
        "3DViewer.Control.rotateYcounterclockwise",
        "3DViewer.Control.rotateZclockwise",
        "3DViewer.Control.rotateZcounterclockwise",
        "3DViewer.Control.moveLeft",
        "3DViewer.Control.moveRight",
        "3DViewer.Control.moveUp",
        "3DViewer.Control.moveDown",
        "3DViewer.Control.homeView",
        "3DViewer.Control.flipView",
        "3DViewer.Control.toggleOrtho",
        "3DViewer.Control.viewFront",
        "3DViewer.Control.viewBack",
        "3DViewer.Control.viewLeft",
        "3DViewer.Control.viewRight",
        "3DViewer.Control.viewTop",
        "3DViewer.Control.viewBottom",
        "3DViewer.Control.noGrid",
        "3DViewer.Control.show10mmGrid",
        "3DViewer.Control.show5mmGrid",
        "3DViewer.Control.show2_5mmGrid",
        "3DViewer.Control.show1mmGrid",
        "3DViewer.Control.materialNormal",
        "3DViewer.Control.materialDiffuse",
        "3DViewer.Control.materialCAD",
        "3DViewer.Control.attributesTHT",
        "3DViewer.Control.attributesSMD",
        "3DViewer.Control.attributesOther",
        "3DViewer.Control.attribute_not_in_posfile",
        "3DViewer.Control.attribute_dnp",
        "3DViewer.Control.showBoundingBoxes",
        "3DViewer.Control.showNavigator",
        "3DViewer.Control.showLayersManager",

        // Sheet navigation (eeschema SCH_NAVIGATE_TOOL): changes which sheet
        // is SHOWN, never the document — the floating sheet panel and the
        // wx hierarchy pane both dispatch changeSheet (sheet-panel).
        "eeschema.NavigateTool.changeSheet",
        "eeschema.NavigateTool.enterSheet",
        "eeschema.NavigateTool.leaveSheet",

        "common.Interactive.cancel",
        "common.Interactive.updateMenu",
        "common.InteractiveSelection",
        "common.InteractiveSelection.selectionTool",
        "common.InteractiveSelection.clear",

        // ---- fork-on-edit (docs/features/project-page/0006, section 17) ----
        // Added when the viewer got KiCad's toolbars and menu bar: a harmless
        // tool that is missing here would offer the fork. Each one was read
        // first: its handler changes view state only, makes no commit, and
        // opens at most a window that cannot edit. The list is one list for
        // the whole process, so anonymous viewers get these hotkeys too.

        // View
        "common.Control.zoomFitSelection",
        "common.Control.toggleGridOverrides",

        // KiCad issues this itself after a units button. No tool binds a
        // handler to it; the tools that are running read it in their loops,
        // and of those a viewer can only have the ruler, which then shows
        // the new units.
        "common.Control.updateUnits",

        // Selection: selecting is already allowed; these only select
        "common.Interactive.selectAll",
        "common.Interactive.unselectAll",
        "common.Interactive.selectSetRect",
        "common.Interactive.selectSetLasso",

        // Copy (0006, D13): the handlers read the selection and write the
        // clipboard. No commit. "Copy with Reference" starts a tool that
        // asks for a point and stays blocked.
        "common.Interactive.copy",
        "common.Interactive.copyAsText",

        // Find. The dialogs only select and zoom. The schematic dialog's
        // replace buttons call the replace code directly, not through an
        // action: what keeps them away is that findAndReplace, the one
        // action that shows them, stays blocked (plain Find hides them).
        // The dialogs' "Show search panel" link is answered in the dialogs
        // (PCBJAM_EDITOR_EVENTS::BlockedLink).
        "common.Interactive.find",
        "common.Interactive.findNext",
        "common.Interactive.findPrevious",
        "common.Interactive.findNextMarker",
        "common.Control.updateFind",

        // Measure (PCB): a ruler on the overlay. The tool it lives in has to
        // become the active tool first; that tool holds viewer tools only
        // (display modes, 3D viewer, measure), each with its own entry here.
        "common.Interactive.measureTool",
        "pcbnew.PCBViewerTools",

        // Help menu: web pages, the hotkey list, the About window
        "common.SuiteControl.help",
        "common.SuiteControl.gettingStarted",
        "common.SuiteControl.listHotKeys",
        "common.SuiteControl.getInvolved",
        "common.SuiteControl.donate",
        "common.SuiteControl.reportBug",
        "common.SuiteControl.about",

        // PCB display options (PCB_DISPLAY_OPTIONS and viewer settings, both in
        // memory). zoneDisplayEnable can raise KiCad's message strip ("Not all
        // zones are filled"); the viewer layout keeps that strip closed.
        "pcbnew.Control.zoneDisplayEnable",
        "pcbnew.Control.zoneDisplayDisable",
        "pcbnew.Control.zoneDisplayOutlines",
        "pcbnew.Control.zoneDisplayTesselation",
        "pcbnew.Control.zoneDisplayToggle",
        "pcbnew.Control.padDisplayMode",
        "pcbnew.Control.viaDisplayMode",
        "pcbnew.Control.trackDisplayMode",
        "pcbnew.Control.graphicOutlines",
        "pcbnew.Control.textOutlines",
        "pcbnew.Control.showRatsnest",
        "pcbnew.Control.ratsnestLineMode",
        "pcbnew.Control.flipBoard",
        "pcbnew.Control.layerAlphaInc",
        "pcbnew.Control.layerAlphaDec",

        // The PCB layer keys (layerTop, layerBottom, layerNext, layerPrev,
        // layerToggle, layerInner1..30) need no entry: they are notify actions,
        // messages and not commands, so they never pass this gate. Outside the
        // router they only call SetActiveLayer.

        // Net highlight: render settings only
        "pcbnew.EditorControl.highlightNet",
        "pcbnew.EditorControl.highlightNetSelection",
        "pcbnew.EditorControl.clearHighlight",
        "pcbnew.EditorControl.toggleLastNetHighlight",
        "pcbnew.EditorControl.toggleNetHighlight",
        "eeschema.EditorControl.highlightNet",
        "eeschema.EditorControl.clearHighlight",
        "eeschema.EditorControl.updateNetHighlighting",
        // The schematic's highlight tool picks its net with the shared picker.
        // The picker only runs the click handler its starter gave it, and every
        // other starter (delete tool, origin tools, local ratsnest) is blocked.
        // Both tools have to become the active tool for it: an activation runs
        // no handler, and each handler of these tools is still asked by name.
        "eeschema.EditorControl.highlightNetTool",
        "eeschema.EditorControl",
        "common.InteractivePicker.pickerTool",
        "common.InteractivePicker",

        // Schematic: which sheet is shown, and what is drawn
        "eeschema.NavigateTool.back",
        "eeschema.NavigateTool.forward",
        "eeschema.NavigateTool.up",
        "eeschema.NavigateTool.previous",
        "eeschema.NavigateTool.next",
        "eeschema.EditorControl.showHiddenPins",
        "eeschema.EditorControl.showHiddenFields",
        "eeschema.EditorControl.showDirectiveLabels",
        "eeschema.EditorControl.showERCErrors",
        "eeschema.EditorControl.showERCWarnings",
        "eeschema.EditorControl.showERCExclusions",
        "eeschema.EditorControl.markSimExclusions",
        "eeschema.EditorControl.showOperatingPointVoltages",
        "eeschema.EditorControl.showOperatingPointCurrents",
        "eeschema.EditorControl.togglePinAltIcons",
        "eeschema.InspectionTool.showBusSyntaxHelp",

        // The other editor of the same project: a browser navigation
        // (ExecuteFile -> window.kicadWebOpenTool), the server decides again.
        "pcbnew.EditorControl.showEeschema",
        "eeschema.EditorControl.showPcbNew",
    };

    return allowed.count( aActionName ) > 0;
}

} // namespace PCBJAM_READ_ONLY
