cmake -S /mnt/olympus/git/lumina/lumina-terminal -B ~/build/lumina-terminal-install \
      -DCMAKE_PREFIX_PATH=$HOME/lumina-dev \
      -DCMAKE_INSTALL_PREFIX=/usr/local \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DBUILD_TESTING=OFF
cmake --build ~/build/lumina-terminal-install -j
sudo cmake --install ~/build/lumina-terminal-install
