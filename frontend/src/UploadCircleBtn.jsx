import React, { useState } from 'react'; // 1. Import useState
import tiktokLogo from './assets/tiktok.svg';
import igLogo from './assets/instagram.svg';
import paperclip from './assets/paperclip.svg';
import add from './assets/add.svg';

function UploadCircleBtn() {
    // 2. Create a state variable to hold the chosen file name
    const [fileName, setFileName] = useState('');

    const handleUploadClick = () => {
        const input = document.createElement('input');
        input.type = 'file';
        input.accept = 'audio/*,video/*';

        // This function triggers ONLY after the user selects a file and hits open
        input.onchange = (event) => {
            const file = event.target.files[0];
            if (file) {
                console.log("File selected:", file.name);
                
                // 3. Save the file name to React state
                setFileName(file.name); 
            }
        };

        input.click();
    };

    return (
        <div className="main-page-div">
            <p>Tap to Listen</p>
            <div className="circle"></div>
            
            <div className="upload-section">
                {/* 4. Display the file name dynamically inside your div if it exists */}
                <div className={fileName ? "input-invis-div has-file" : "input-invis-div"}>
                    {fileName && <p className="file-status">Selected: {fileName}</p>}
                </div>
                
                <img onClick={handleUploadClick} className="add-svg" src={add} alt="add" />
                
                <div className='upload-div' onClick={handleUploadClick}>
                    <img alt="paperclip svg" src={paperclip} />
                    <p>Upload a snippet</p>
                </div>
                
                <div className='upload-div' onClick={handleUploadClick}>
                    <img alt="tiktok logo" src={tiktokLogo} />
                    <p>Import from TikTok</p>
                </div>
                
                <div className='upload-div' onClick={handleUploadClick}>
                    <img alt="instagram logo" src={igLogo} />
                    <p>Import from Instagram</p>
                </div>
            </div>
            
            <div className="result-frame"></div>
        </div>
    );
}

export default UploadCircleBtn;