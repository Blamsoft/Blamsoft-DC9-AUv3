/*
	Copyright (C) 2015 Apple Inc. All Rights Reserved.
	See LICENSE.txt for this sample’s licensing information
	
	Abstract:
	View controller for the DC9 audio unit. This is the app extension's principal class, responsible for creating both the audio unit and its view.
*/

import UIKit
import CoreAudioKit

open class DC9ViewController: AUViewController, AUAudioUnitFactory {
    // MARK: Properties
    
    @IBOutlet weak var toneSlider: BWCircularSlider!
    @IBOutlet weak var driveSlider: BWCircularSlider!
    @IBOutlet weak var mixSlider: BWCircularSlider!
    @IBOutlet weak var levelSlider: BWCircularSlider!
    
    // Tone Slider
    @IBAction func toneSliderChanged(_ sender: BWCircularSlider) {
        toneParameter?.setValue(Float(0 + 11*sender.knobValue), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.1f", toneParameter!.value)
    }
    
    @IBAction func toneSliderDidBegin(_ sender: BWCircularSlider) {
        toneParameter?.setValue(toneParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func toneSliderDidEnd(_ sender: BWCircularSlider) {
        toneParameter?.setValue(Float(0 + 11*sender.knobValue), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.1f", toneParameter!.value)
    }
    
    // Drive Slider
    @IBAction func driveSliderChanged(_ sender: BWCircularSlider) {
        driveParameter?.setValue(Float(0 + 11*sender.knobValue), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.1f", driveParameter!.value)
    }
    
    @IBAction func driveSliderDidBegin(_ sender: BWCircularSlider) {
        driveParameter?.setValue(driveParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func driveSliderDidEnd(_ sender: BWCircularSlider) {
        driveParameter?.setValue(Float(0 + 11*sender.knobValue), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.1f", driveParameter!.value)
    }
    
    // Mix Slider
    @IBAction func mixSliderChanged(_ sender: BWCircularSlider) {
        mixParameter?.setValue(Float(100*sender.knobValue), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.0f", mixParameter!.value)
    }
    
    @IBAction func mixSliderDidBegin(_ sender: BWCircularSlider) {
        mixParameter?.setValue(mixParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func mixSliderDidEnd(_ sender: BWCircularSlider) {
        mixParameter?.setValue(Float(100*sender.knobValue), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.0f", mixParameter!.value)
    }
    
    // Level Slider
    @IBAction func levelSliderChanged(_ sender: BWCircularSlider) {
        levelParameter?.setValue(Float(0 + 11*sender.knobValue), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.1f", levelParameter!.value)
    }
    
    @IBAction func levelSliderDidBegin(_ sender: BWCircularSlider) {
        levelParameter?.setValue(levelParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func levelSliderDidEnd(_ sender: BWCircularSlider) {
        levelParameter?.setValue(Float(0 + 11*sender.knobValue), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.1f", levelParameter!.value)
    }

    /*
		When this view controller is instantiated within the DC9App, its
        audio unit is created independently, and passed to the view controller here.
	*/
    open var audioUnit: AUv3DC9? {
        didSet {
			/*
				We may be on a dispatch worker queue processing an XPC request at 
                this time, and quite possibly the main queue is busy creating the 
                view. To be thread-safe, dispatch onto the main queue.
				
				It's also possible that we are already on the main queue, so to
                protect against deadlock in that case, dispatch asynchronously.
			*/
			DispatchQueue.main.async {
				if self.isViewLoaded {
					self.connectViewWithAU()
				}
			}
        }
    }
	
    var toneParameter: AUParameter?
    var driveParameter: AUParameter?
    var levelParameter: AUParameter?
    var mixParameter: AUParameter?
	var parameterObserverToken: AUParameterObserverToken?
    
	/*
		This implements the required `NSExtensionRequestHandling` protocol method.
		Note that this may become unnecessary in the future, if `AUViewController`
        implements the override.
	*/
	open override func beginRequest(with context: NSExtensionContext) { }
	
	/*
		This implements the required `AUAudioUnitFactory` protocol method.
		When this view controller is instantiated in an extension process, it 
        creates its audio unit.
	*/
	open func createAudioUnit(with componentDescription: AudioComponentDescription) throws -> AUAudioUnit {
        audioUnit = try AUv3DC9(componentDescription: componentDescription, options: [])

        return audioUnit!
	}

	open override func viewDidLoad() {
		super.viewDidLoad()
		
        guard audioUnit != nil else { return }

        connectViewWithAU()
	}
	
	/*
		We can't assume anything about whether the view or the AU is created first.
		This gets called when either is being created and the other has already 
        been created.
	*/
    func parameterObserver (_ address: AUParameterAddress, value: AUValue) -> Void {
        DispatchQueue.main.async {
            if address == self.toneParameter!.address {
                self.toneSlider.displayText = String(format: "%.1f", self.toneParameter!.value)
                self.toneSlider.knobValue = self.toneParameter!.value/11
                self.toneSlider.setNeedsDisplay()
            }
            else if address == self.driveParameter!.address {
                self.driveSlider.displayText = String(format: "%.1f", self.driveParameter!.value)
                self.driveSlider.knobValue = self.driveParameter!.value/11
                self.driveSlider.setNeedsDisplay()
            }
            else if address == self.mixParameter!.address {
                self.mixSlider.displayText = String(format: "%.0f", self.mixParameter!.value)
                self.mixSlider.knobValue = self.mixParameter!.value/100
                self.mixSlider.setNeedsDisplay()
            }
            else if address == self.levelParameter!.address {
                self.levelSlider.displayText = String(format: "%.1f", self.levelParameter!.value)
                self.levelSlider.knobValue = self.levelParameter!.value/11
                self.levelSlider.setNeedsDisplay()
            }
        }
    }
    
	func connectViewWithAU() {
		guard let paramTree = audioUnit?.parameterTree else { return }

        toneParameter = paramTree.value(forKey: "tone") as? AUParameter
        driveParameter = paramTree.value(forKey: "drive") as? AUParameter
        levelParameter = paramTree.value(forKey: "level") as? AUParameter
        mixParameter = paramTree.value(forKey: "mix") as? AUParameter
		
		parameterObserverToken = paramTree.token(byAddingParameterObserver: parameterObserver)
        
        parameterObserver(toneParameter!.address, value: toneParameter!.value)
        parameterObserver(driveParameter!.address, value: driveParameter!.value)
        parameterObserver(levelParameter!.address, value: levelParameter!.value)
        parameterObserver(mixParameter!.address, value: mixParameter!.value)
	}
}
