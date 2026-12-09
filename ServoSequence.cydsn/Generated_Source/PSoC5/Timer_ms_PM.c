/*******************************************************************************
* File Name: Timer_ms_PM.c
* Version 2.80
*
*  Description:
*     This file provides the power management source code to API for the
*     Timer.
*
*   Note:
*     None
*
*******************************************************************************
* Copyright 2008-2017, Cypress Semiconductor Corporation.  All rights reserved.
* You may use this file only in accordance with the license, terms, conditions,
* disclaimers, and limitations in the end user license agreement accompanying
* the software package with which this file was provided.
********************************************************************************/

#include "Timer_ms.h"

static Timer_ms_backupStruct Timer_ms_backup;


/*******************************************************************************
* Function Name: Timer_ms_SaveConfig
********************************************************************************
*
* Summary:
*     Save the current user configuration
*
* Parameters:
*  void
*
* Return:
*  void
*
* Global variables:
*  Timer_ms_backup:  Variables of this global structure are modified to
*  store the values of non retention configuration registers when Sleep() API is
*  called.
*
*******************************************************************************/
void Timer_ms_SaveConfig(void) 
{
    #if (!Timer_ms_UsingFixedFunction)
        Timer_ms_backup.TimerUdb = Timer_ms_ReadCounter();
        Timer_ms_backup.InterruptMaskValue = Timer_ms_STATUS_MASK;
        #if (Timer_ms_UsingHWCaptureCounter)
            Timer_ms_backup.TimerCaptureCounter = Timer_ms_ReadCaptureCount();
        #endif /* Back Up capture counter register  */

        #if(!Timer_ms_UDB_CONTROL_REG_REMOVED)
            Timer_ms_backup.TimerControlRegister = Timer_ms_ReadControlRegister();
        #endif /* Backup the enable state of the Timer component */
    #endif /* Backup non retention registers in UDB implementation. All fixed function registers are retention */
}


/*******************************************************************************
* Function Name: Timer_ms_RestoreConfig
********************************************************************************
*
* Summary:
*  Restores the current user configuration.
*
* Parameters:
*  void
*
* Return:
*  void
*
* Global variables:
*  Timer_ms_backup:  Variables of this global structure are used to
*  restore the values of non retention registers on wakeup from sleep mode.
*
*******************************************************************************/
void Timer_ms_RestoreConfig(void) 
{   
    #if (!Timer_ms_UsingFixedFunction)

        Timer_ms_WriteCounter(Timer_ms_backup.TimerUdb);
        Timer_ms_STATUS_MASK =Timer_ms_backup.InterruptMaskValue;
        #if (Timer_ms_UsingHWCaptureCounter)
            Timer_ms_SetCaptureCount(Timer_ms_backup.TimerCaptureCounter);
        #endif /* Restore Capture counter register*/

        #if(!Timer_ms_UDB_CONTROL_REG_REMOVED)
            Timer_ms_WriteControlRegister(Timer_ms_backup.TimerControlRegister);
        #endif /* Restore the enable state of the Timer component */
    #endif /* Restore non retention registers in the UDB implementation only */
}


/*******************************************************************************
* Function Name: Timer_ms_Sleep
********************************************************************************
*
* Summary:
*     Stop and Save the user configuration
*
* Parameters:
*  void
*
* Return:
*  void
*
* Global variables:
*  Timer_ms_backup.TimerEnableState:  Is modified depending on the
*  enable state of the block before entering sleep mode.
*
*******************************************************************************/
void Timer_ms_Sleep(void) 
{
    #if(!Timer_ms_UDB_CONTROL_REG_REMOVED)
        /* Save Counter's enable state */
        if(Timer_ms_CTRL_ENABLE == (Timer_ms_CONTROL & Timer_ms_CTRL_ENABLE))
        {
            /* Timer is enabled */
            Timer_ms_backup.TimerEnableState = 1u;
        }
        else
        {
            /* Timer is disabled */
            Timer_ms_backup.TimerEnableState = 0u;
        }
    #endif /* Back up enable state from the Timer control register */
    Timer_ms_Stop();
    Timer_ms_SaveConfig();
}


/*******************************************************************************
* Function Name: Timer_ms_Wakeup
********************************************************************************
*
* Summary:
*  Restores and enables the user configuration
*
* Parameters:
*  void
*
* Return:
*  void
*
* Global variables:
*  Timer_ms_backup.enableState:  Is used to restore the enable state of
*  block on wakeup from sleep mode.
*
*******************************************************************************/
void Timer_ms_Wakeup(void) 
{
    Timer_ms_RestoreConfig();
    #if(!Timer_ms_UDB_CONTROL_REG_REMOVED)
        if(Timer_ms_backup.TimerEnableState == 1u)
        {     /* Enable Timer's operation */
                Timer_ms_Enable();
        } /* Do nothing if Timer was disabled before */
    #endif /* Remove this code section if Control register is removed */
}


/* [] END OF FILE */
