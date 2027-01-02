# Where everything goes

> **DRAFT.** Nothing here is final.

Every window that opens over the app today, and every part in the inventory, with what takes its place. **This is a proposal.** It was worked out from the code, without running each one.

## The dialogs and wizards

The 84 classes in the code that are a `QDialog` or a `QWizard`. Charts and tiles are in the *Charts* group.

### Done where you are: 13

| Today | Becomes |
| --- | --- |
| `AddPerspectiveDialog` | New perspective, in the menu beside the tabs. Type its name |
| `PerspectiveDialog` | The perspectives menu, beside the tabs: rename, drag, delete |
| `EditIntervalDialog`, `RenameIntervalDialog` | Click the interval’s name |
| `FilterSimilarDialog` | “Show only ones like this”, then chips |
| `EditNamedSearches` | Kept filters, behind the filter button |
| `LinkDialog` | “I did it on Fri”, in How it went and in the menu |
| `MetadataDialog` | The line itself, in the details of an activity |
| `MetricOverrideDialog` | The number itself. It says it was changed, with a way back |
| `GColorDialog` | The colour picker, beside the colour |
| `FindDialog` | Ctrl+F, in the table |
| `RouteDropDialog` | A menu where you let go: compare that ride, or every time you rode that segment |
| `FolderNameDialog` | Type the folder’s name in the list |

### In the side panel: 18

| Today | Becomes |
| --- | --- |
| `EditSeasonDialog`, `EditPhaseDialog`, `EditSeasonEventDialog` | The panel for each, as in Plan |
| `CalendarSyncDialog` | The panel, with the calendar as the preview |
| `ManualActivityWizard` | Add an activity, planned or done. One panel, not a wizard |
| `RepeatPlanWizard`, `ImportPlanWizard`, `ExportPlanWizard` | The panel, with a preview in the calendar and Use this plan |
| `AddIntervalDialog` | Find intervals: how hard, how long. The chart shows them as you change it |
| `ReferenceLineDialog`, `ExhaustionDialog` | Notes and marks on a chart, listed in its panel |
| `ChartSettings`, `OverviewConfigDialog`, `GcWindowDialog` | `ChartSettings` |
| `EditUserSeriesDialog`, `EditUserAxisDialog`, `EditSharedParametersDialog`, `EditUserDataDialog` | Curves, axes and shared options, in the chart’s panel |

### A page of its own: 24

| Today | Becomes |
| --- | --- |
| `AthleteConfigDialog` | The athlete’s pages, behind the initials |
| `ChooseCyclistDialog` | Athletes. See `ScreenAthletes` |
| `RideImportWizard` | Import. See `ScreenImport`. Skipped when nothing needs an answer |
| `CloudServiceSyncDialog` | Import, for an account. Sending works the same way |
| `ManualDataProcessorDialog`, `ManageFixPyScriptsDialog`, `EditFixPyScriptDialog` | Fix data. See `ScreenFixData` |
| `AnomalyDialog`, `PasteSpecialDialog`, `XDataDialog`, `XDataSettingsDialog`, `XDataSeriesSettingsDialog` | Recorded data. See `ScreenDataEditor` |
| `EditUserMetricDialog` | Your own metric: a page in Settings, with its answer on a real activity |
| `EstimateCPDialog`, `SolveCPDialog`, `ToolsRhoEstimator`, `VDOTCalculator`, `WheelSizeCalculator` | Calculators, in the Library. See `ScreenCalculator` |
| `WorkoutWizard` | The workout editor, already drawn in Train |
| `MultiDeviceDialog` | The list of sensors, by what is measured |
| `AddTileWizard`, `CloudDBChartListDialog`, `CloudDBUserMetricListDialog` | The Library: *Yours*, *Curated* or *Everyone’s*, for every kind of thing. Tiles are there too |
| `HelpWindow` | The Help menu, going to the web |

### A page with steps: 11

| Today | Becomes |
| --- | --- |
| `NewAthleteWizard` | Home on the first day: bring in your training, then what you are training for |
| `AddCloudWizard`, `OAuthDialog` | Add an account: which one, sign in, what to send and fetch |
| `AddDeviceWizard` | Add a sensor, only for the few that can’t be found by themselves |
| `DownloadRideDialog` | From a device: which one, which activities, bring them in |
| `SplitActivityWizard`, `MergeActivityWizard` | Split and join, on a picture. See `ScreenSplit` |
| `TrainerDayDownloadDialog`, `TredictWorkoutDownload`, `StravaRoutesDownload` | The Library, under *Everyone’s*. Each service is a place it looks, and not a window |
| `GenerateHeatMapDialog` | Heat map: which activities, then the map itself, which can be saved |

### A line, and it carries on: 5

| Today | Becomes |
| --- | --- |
| `CloudServiceUploadDialog` | “Sent to Strava”, or a notice on the account if it failed |
| `MeasuresDownload` | A line while it works, then “12 weights brought in” |
| `ImportChartDialog` | The chart is added, with Undo |
| `WorkoutImportDialog`, `LibrarySearchDialog` | They go into the Library, with a line that counts |

### Still stops you: 3

| Today | Becomes |
| --- | --- |
| `SaveOnExitDialogWidget` | Closing with activities that aren’t saved. The one list, with what changed |
| `GcUpgradeExecuteDialog` | Upgrading an athlete’s files, with Back up first |
| `SaveSingleDialogWidget` | Saving a change to a file that can’t hold it: save as JSON and keep the original, or not. Otherwise Ctrl+S saves |

- Deleting an athlete and moving the library stop you too. Today they are message boxes, not classes of their own.
- So five questions may stop you. Asking before a file is converted stays.

### The shared window, and no design of its own: 6

| Today | Becomes |
| --- | --- |
| `AboutDialog` | About, in the shared window |
| `GcUpgradeLogDialog` | What’s new: a line on Home, opening the web |
| `CloudDBAcceptConditionsDialog`, `CloudDBAcceptTelemetryDialog` | One line beside *Share it*, and a question in Settings. Looking doesn’t ask |
| `CloudDBUpdateAvailableDialog` | A notice behind the initials |
| `GcCrashDialog` | Seems unused. If it returns, a page at the start |

### Looking after what you shared: 4

| Today | Becomes |
| --- | --- |
| `CloudServiceDialog` | A list of folders, inside Add an account |
| `CloudDBChartObjectDialog`, `CloudDBUserMetricObjectDialog`, `CloudDBChartShowPictureDialog` | *Give it to somebody*, on the thing itself. One page for charts, metrics, workouts, plans and courses |

## Everything else in the inventory

| In the inventory | Becomes | Drawn in |
| --- | --- | --- |
| Main window, startup screen | Opens on Home. While it loads, the frame is there and the line at the top moves | `Progress` |
| Menu bar | Stays the system’s, as the full index. Seven menus, in the new words | `Menu` |
| View bar, athlete tabs | The rail, and the list behind the initials | `Rail`, `ScreenAthletes` |
| Toolbar | Gone. Each item is where it is used | `PageHeader`, `SearchField` |
| Chart tabs, perspectives | Tabs, with the name of the perspective first | `Tabs` |
| Tabs inside pages | One long page with headings and a search box | `SidePanel` |
| Dividers | One | `Divider` |
| Sidebars and their sections | One list of your training. The rest is in the Library | `TrainingList` |
| Compare pane | Compare, on the page: tick up to five | `TrainingList`, `Table` |
| Panels over a chart | The legend and the sentence, or the side panel | `Legend`, `AnswerLine`, `SidePanel` |
| Right-click and button menus | One menu for each thing, the same wherever you open it | `Menu` |
| Message boxes | About 240 become a line with Undo, a notice, or a sentence under the field | `Toast`, `Notice`, `TextField` |
| File and folder choosers | Stay the system’s | `FileField` |
| Settings, the app’s and the athlete’s | Designed already | Settings, on the canvas |
| Buttons, tick boxes, choices, text, numbers, dates | One of each | Actions, Choosing, Entering |
| Metric, colour, folder and icon pickers | One of each, and icons use the same picker as metrics | `Picker`, `ColourPicker`, `FileField` |
| Formula and script editors | One | `FormulaEditor` |
| Activity details | Changed line by line | `PropertyList` |
| Rating, tags, text that opens out | Effort and stars, chips, “More” | `EffortField`, `Chip` |
| Activity list | The training list. The Navigator chart is a table | `TrainingList`, `Table` |
| Lists in settings and wizards | One list with its actions | `RowActions` |
| Data tables, cells we draw | One table | `Table` |
| Calendar, month picker, mini calendar | One calendar, and one small one for dates | `CalendarItem`, `DateField` |
| Agenda | Gone, replaced by Home | |
| Plan adherence | How it went, in Plan | On the canvas |
| Train’s control bar | Buttons for riding | `RideControls` |
| Telemetry, meters over video | One live number, one strip | `LiveNumber` |
| Live plots, video, web pages | The charting engine. Video keeps its insides. Web charts in Python still work, but are deprecated: no new ones, and none in the Library | `RideChart` |
| Activity, live and route maps, heat map | One way to draw a route | `RouteMap` |
| Notifications in Train | A line at the foot, large | `Toast` |
| Progress | Two | `Progress` |
| First run | Home, and an empty state in the others | `Empty` |
| Empty charts | Six reasons | `ChartStates` |
| Tooltips, help | One tooltip. F1 for the wiki | `Tooltip` |
| Icons | One set | `Icons` |
| Drag and drop | One way of showing it | `DragAndDrop` |
| Movement | One setting, four lengths | `Motion` |
| Athlete page | Athletes | `ScreenAthletes` |
