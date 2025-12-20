# Quality of Life (QoL): SSH Passwordless Log In

to log into a machine with SSH *without a password*, you need to set up *public key authentication*. below is the minimal, correct sequence that works on Linux and macOS.

this sequence assumes that `ssh` and `ssh-copy-id` are available on your host system. confirm this with:

```sh
ssh -V
ssh-copy-id -h
```

## 1. Generate an SSH Key

check whether you already have a key:

```sh
ls ~/.ssh/id_ed25519.pub
```

if not, generate one:

```
ssh-keygen -t ed25519
```

press `Enter` for all prompts unless you want a custom path or passphrase.

## 2. Copy Your Public Key to the Remote Machine

use `ssh-copy-id`:

```
ssh-copy-id $SSH_USER@$DEVICE_ID # e.g `SSH_USER=root` + `DEVICE_ID=192.168.178.25
```

## 3. Test SSH Login

now try:

```
ssh $SSH_USER@$DEVICE_ID
```

now it should log in without asking for a password. this also includes other SSH-based tools like `scp` ( secure file copy ).
