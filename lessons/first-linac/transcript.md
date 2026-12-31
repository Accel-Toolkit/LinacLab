# Your first proton linac

[Video lesson](https://github.com/Accel-Toolkit/LinacLab/releases/download/v0.8.0/LinacLab-first-design.mp4) · [Follow the steps](README.md) · [English captions](LinacLab-first-design.srt)

This transcript follows the chapter markers in the MP4. Every design field starts empty. This lesson uses LinacLab 0.8.0 with recorded Qt interactions and synthetic English narration. The appearance of system file dialogs varies by platform.

## 00:00  ·  Design a 30 MeV linac

**From a blank project**

Let's build a proton linac from scratch. We'll enter the beam, design a cavity and its focusing period, then find which of four layouts is shortest.

## 00:10  ·  Start with zero sections

**Start from zero**

Launch LinacLab and click New project. No design is loaded. You can also get here with Command N on a Mac.

**An empty beam form**

The form is empty. We'll fill in each field together. Pause at the end of each page to compare your entries before moving on.

## 00:26  ·  Beam and optics

**Name the design**

Click the project name and type First proton linac.

**Proton rest energy**

For a proton, enter nine hundred thirty eight point two seven two zero eight eight one six. That's its rest energy in megaelectronvolts.

**Give it a charge**

Type one for charge. The sign is positive for a proton.

**Injection energy**

The kinetic energy at the entrance is ten megaelectronvolts. Type ten here.

**Beam current**

Enter five milliamps. The solver uses this current to calculate beam loading.

**Match the beam**

Choose Matched. This asks the solver to find the input beam optics from the first stable focusing period.

**Horizontal emittance**

For the horizontal normalized emittance, enter zero point two in millimetre milliradians.

**Vertical emittance**

Enter zero point two again for the vertical plane. Both planes now start with the same emittance.

**Aperture check**

Set the envelope to four. Clearance will be measured against four times the root-mean-square beam size. This linear model omits space charge.

**Tracking precision**

Set one step per interval for this exercise. For a detailed study, repeat the calculation with finer steps to check convergence.

**Phase convention**

Choose Work phase. We'll enter the accelerating phases in this convention on the last page.

**Create section one**

Check the beam inputs. Click Add first section to start defining the accelerator.

## 01:45  ·  Define the cavity

**Name the section**

Type Injector as the section name. It will appear on the schematic.

**Set the exit energy**

Enter thirty for the target. That's the final energy, so we need a gain of twenty megaelectronvolts.

**Set the RF frequency**

Enter one hundred sixty two point five megahertz. We're using an analytic cavity, so we can calculate the field without importing a map.

**Choose a geometry**

Set the geometric beta to zero point one two. Together with frequency, this sets the cell length.

**Limit the gradient**

Enter five megavolts per metre for the accelerating gradient. We'll let the solver reduce the drive where necessary.

**Build each cavity**

Type two cells. This describes the inside of one cavity. We'll choose the number of cavities in each module separately.

**Select the RF mode**

Choose pi mode. The field changes sign between adjacent cells.

**Tube radius**

Enter twenty millimetres for the tube radius. This field takes the radius, so don't double it.

**Tube fraction**

Enter zero for the tube fraction. We're using the simplest two cell geometry here.

**Check the cavity**

Check the frequency, geometric beta, gradient and two cells. Click Continue to place the cavities and magnets.

## 02:53  ·  Assemble a period

**Choose the lattice**

Choose Doublet. Two quadrupoles will focus the beam in each period.

**Set the repeat unit**

Type one module per focusing period. This makes it easy to count modules in the final drawing.

**Pack the module**

Enter two cavities per module for the baseline. This is the number we'll vary in the optimization.

**Separate the cavities**

Set the gap between cavities to eighty millimetres.

**Warm gap**

Enter one hundred fifty millimetres for the warm gap.

**End gap**

Set the end gap to seventy five millimetres.

**Tail length**

Enter one hundred millimetres for the tail. We'll keep these distances fixed across the four trials.

**Transverse focusing**

For matched focusing, set the transverse phase advance to fifty degrees per period.

**Quadrupole limit**

Limit the quadrupole gradient to eighty tesla per metre.

**Magnet length**

Set the length of each quadrupole to two hundred millimetres.

**Magnet spacing**

Leave one hundred millimetres between the quadrupoles. Enter that distance here.

**Magnet bore**

Enter thirty millimetres for the magnet bore radius.

**Check the period**

Look over both columns. We want one doublet, one module and two cavities in each period. Click Continue.

## 03:59  ·  Phase and limits

**Start the phase ramp**

Begin the synchronous phase ramp at minus thirty two degrees. Include the minus sign.

**End the ramp**

Enter minus twenty two degrees for the end of the ramp.

**Phase increment**

Enter a positive step of two degrees. The phase moves toward zero as we go from cavity to cavity.

**Meet the target**

Choose Trim last. The solver can reduce the drive in the last period to reach thirty megaelectronvolts.

**Control the drive**

Choose automatic field control so the solver can respect our operating limits.

**Field scale**

Set the scale to one. That leaves the full design gradient available.

**Beam power limit**

Limit the beam power to fifteen kilowatts per cavity.

**Longitudinal motion**

Enter eighty five degrees for the longitudinal phase advance limit. This applies over a period. The negative phases on the left are settings for individual cavities.

**Finish the design**

Check both minus signs and the two limits. Click Create project. This builds the section from the values we just entered.

## 04:57  ·  Inspect the design

**Read the schematic**

Read the period from left to right. You should see two quadrupoles and two cavities. The solver will repeat this pattern until the beam reaches our target.

**Review the beam**

Click Beam. LinacLab recognizes the rest energy and charge as a proton. Verify ten megaelectronvolts, five milliamps and the Injector in the section sequence.

**Check the model**

Open RF and fields. The analytic model uses our frequency and geometry. This is also where you'd import a one-dimensional field map for a measured cavity.

**Review the limits**

Click Phase and limits to check the phase ramp and the constraints you entered.

**Check the cavity**

Open Transit time factor. The horizontal axis is particle speed divided by the speed of light. Our curve peaks near a beta of zero point one six eight. This tells us where transit time reduces the effective voltage the least.

## 05:50  ·  Save and run

**Save the baseline**

Save the baseline before optimizing. Use File, Save project as, or the save button for this new file.

**Project file**

Choose a working folder and save the file as First proton linac, with the JSON extension. This is the file to reopen for editing.

**Ready to run**

Check the project name. If you're following along, pause here and make sure the section target is thirty and Trim last is selected.

**Calculate once**

Click Run design at the top right. This calculates one layout. Look below the tabs for a completion message, even when the calculation takes less than a second.

## 06:28  ·  Read the results

**Read the baseline**

In Results, check the top row. We reached thirty megaelectronvolts with sixteen cavities in just over thirteen metres. With two cavities per module, that's eight modules.

**Read the envelope**

The beam envelope plot shows the horizontal and vertical root-mean-square beam sizes along the line. Hover over a trace for a local value. Check minimum clearance separately in the top row.

**Inspect the phases**

Open Phase advance. Use per period to check a period limit, or per metre to compare periods of different lengths.

**Read the traces**

The transverse traces describe horizontal and vertical focusing. The longitudinal trace comes from the accelerating fields. These values describe the local period, so they can rise or fall along the line.

**Change the units**

Use the same menu to choose phase advance per metre.

**Compare the scales**

Here the angles are divided by period length. Use this scale to compare sections with different period lengths.

**See individual rows**

Click Data tables. Open the table selector and choose Cavities.

**Inspect the numbers**

Scroll to the last row. Check that cavity sixteen brings the energy to thirty. You can save this table for a separate analysis.

**Review the checks**

Open Checks. Resolve any warnings before comparing designs. These checks only cover the constraints in this model.

## 07:46  ·  Build an empty grid

**Start a blank search**

Open Optimization. The parameter grid has no variables and no ranking yet. We'll define the whole search here.

**Add the first row**

Click Add variable once. One row lets us change a single design input.

**Choose the section**

Open the section list and select Injector. The number one identifies the first section.

**Choose the variable**

Open the parameter list and choose Cavities per module. We're changing how the cavities are grouped while keeping our beam and target fixed.

**Enter four values**

Type one, two, three and four, separated by commas. Leave the link empty. Each value gives us one trial.

**Choose a ranking**

Open Ranking and choose Shortest length. The solver will compare the total length of each feasible design.

**Save the search**

Confirm that there are four trials. Click Export in the grid to save the search settings separately.

**Grid file**

Name this file grid, with the JSON extension. To repeat the search later, open the baseline project, then import this grid under Optimization.

**Compare four layouts**

Click Run scan in the grid. The top right Run design button would only recalculate the current project. After the search, LinacLab applies the best feasible layout.

## 08:59  ·  Compare all four trials

**Find the winner**

In Results, open Data tables and select Design candidates. Find the selected row. Trial three has three cavities per module, six modules, and eighteen cavities overall.

**Length versus count**

Here are the four results. One cavity per module uses the fewest cavities, but takes over seventeen metres. Three per module wins on length. Compared with our baseline, two extra cavities save about fifty four centimetres, because we need two fewer focusing periods.

## 09:30  ·  Export and save

**Export the result**

Choose Export design to keep the calculation. This archive contains the selected project, numerical results, and the files needed to inspect the lattice.

**Design archive**

Save the zip file in your working folder. Extract it before opening the lattice deck, so the accompanying field maps stay together.

**Save a separate copy**

Now open File and choose Save project as. This keeps the baseline intact.

**Name the winner**

Add a dash and the word optimized to the file name. Save it beside the original.

## 10:00  ·  Reopen and verify

**Test the saved file**

Click the open folder button and choose the optimized project we just saved.

**Verify the new period**

Look at the period. We now have three cavities beside the doublet. Click Run design again to check what the saved file produces.

**Confirm the result**

The reopened project gives the same energy, length and eighteen cavities. Go back to Sections and click Full section.

**Count the modules**

Count the six modules. Each has three cavities. We saved just over half a metre by removing two focusing periods, even though we added two cavities.

## 10:33  ·  Practice

**Try a second objective**

For practice, reopen the baseline you saved, import your grid and rank by fewest cavities. Compare the fifteen cavity solution with the shortest one you just built.
