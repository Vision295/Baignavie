# Baignavie

### To run
terminal A : 
`uv run sensor-simulator`

terminal B : 
`uv run streamlit run src/poc/dashboard.py`


# FIX on linux
### Check dialout group
getent group dialout
grep '^dialout:' /etc/group

### Edit group file and remove duplicate dialout entries
sudo vigr

### Validate group configuration
sudo grpck

### Add user to dialout
sudo gpasswd -a "$USER" dialout

### Activate group in current terminal
newgrp dialout

### Verify membership
id -nG

## Check Arduino serial port permissions
ls -l /dev/ttyACM0
